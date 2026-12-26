package com.alannaxuper.installer;

import android.content.Context;
import android.net.Uri;
import android.util.Base64;

import com.jcraft.jsch.ChannelExec;
import com.jcraft.jsch.ChannelSftp;
import com.jcraft.jsch.JSch;
import com.jcraft.jsch.Session;
import com.jcraft.jsch.SftpProgressMonitor;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.NetworkInterface;
import java.net.Socket;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.Collections;
import java.util.Properties;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicReference;

public class WebOsInstaller {

    public static final String MANIFEST_URL =
            "https://raw.githubusercontent.com/unlockerstore/alannaxuper-webos/main/version.json";
    public static final String APP_ID = "com.alannaxuper.tv";
    private static final int WEBOS_SSH_PORT = 9922;

    public static class ReleaseInfo {
        public String version = "";
        public String ipkUrl = "";
        public String changelog = "";
        public String releaseDate = "";
    }

    public interface ProgressListener {
        void onProgress(int percent, String status);
        void onLog(String line);
    }

    public static ReleaseInfo fetchLatestRelease() throws Exception {
        String raw = httpGetString(MANIFEST_URL + "?t=" + System.currentTimeMillis(), 12000);
        JSONObject j = new JSONObject(raw);
        ReleaseInfo info = new ReleaseInfo();
        info.version = j.optString("version", "");
        info.ipkUrl = j.optString("ipkUrl", "");
        info.changelog = j.optString("changelog", "");
        info.releaseDate = j.optString("releaseDate", "");
        if (info.ipkUrl.isEmpty()) {
            throw new Exception("version.json no contiene ipkUrl");
        }
        return info;
    }

    public static String scanLocalTvIp(ProgressListener listener) {
        String localIp = findLocalWifiIpv4();
        if (localIp == null) {
            listener.onLog("No se detectó IP Wi-Fi local.");
            return null;
        }
        int lastDot = localIp.lastIndexOf('.');
        if (lastDot < 0) return null;
        String prefix = localIp.substring(0, lastDot + 1);
        listener.onLog("Escaneando subred " + prefix + "1-254 en puerto 9922...");

        ExecutorService pool = Executors.newFixedThreadPool(48);
        AtomicReference<String> found = new AtomicReference<>(null);
        CountDownLatch latch = new CountDownLatch(254);

        for (int i = 1; i <= 254; i++) {
            final String ip = prefix + i;
            pool.execute(() -> {
                try {
                    if (found.get() == null && !ip.equals(localIp)) {
                        try (Socket s = new Socket()) {
                            s.connect(new InetSocketAddress(ip, WEBOS_SSH_PORT), 320);
                            found.compareAndSet(null, ip);
                        }
                    }
                } catch (Exception ignored) {
                } finally {
                    latch.countDown();
                }
            });
        }
        try {
            latch.await();
        } catch (InterruptedException ignored) {
        } finally {
            pool.shutdownNow();
        }
        return found.get();
    }

    private static String findLocalWifiIpv4() {
        try {
            for (NetworkInterface ni : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                if (!ni.isUp() || ni.isLoopback()) continue;
                for (InetAddress addr : Collections.list(ni.getInetAddresses())) {
                    if (addr instanceof Inet4Address && !addr.isLoopbackAddress()) {
                        String ip = addr.getHostAddress();
                        if (ip != null && (ip.startsWith("192.168.") || ip.startsWith("10.") || ip.startsWith("172."))) {
                            return ip;
                        }
                    }
                }
            }
        } catch (Exception ignored) {
        }
        return null;
    }

    public static void installToTv(
            Context ctx,
            String tvIp,
            String passphrase,
            String ipkUrl,
            Uri localIpkUri,
            ProgressListener listener) throws Exception {

        listener.onProgress(5, "Obteniendo llave SSH de la TV...");
        byte[] keyBytes = downloadBytes("http://" + tvIp + ":9991/webos_rsa", 6000);
        listener.onLog("Llave webos_rsa descargada (" + keyBytes.length + " bytes).");

        File ipkFile = new File(ctx.getCacheDir(), "alannaxuper_install.ipk");
        if (localIpkUri != null) {
            listener.onProgress(15, "Leyendo archivo .ipk local...");
            copyUriToFile(ctx, localIpkUri, ipkFile);
            listener.onLog("Archivo local listo (" + (ipkFile.length() / 1048576) + " MB).");
        } else {
            listener.onProgress(10, "Descargando AlannaXuper desde GitHub...");
            listener.onLog("Descargando: " + ipkUrl);
            downloadFileWithProgress(ipkUrl, ipkFile, (pct) ->
                    listener.onProgress(10 + (pct * 35) / 100, "Descargando de GitHub: " + pct + "%"));
            listener.onLog("Descarga completada (" + (ipkFile.length() / 1048576) + " MB).");
        }

        listener.onProgress(48, "Conectando por SSH a " + tvIp + ":9922...");
        Session session = openWebOsSession(tvIp, keyBytes, passphrase);
        try {
            listener.onLog("Conexión SSH establecida (prisoner@" + tvIp + ").");
            long totalBytes = ipkFile.length();
            String remotePath = null;

            ChannelSftp sftp = (ChannelSftp) session.openChannel("sftp");
            sftp.connect(10000);
            try {
                String pwd = "";
                try { pwd = sftp.pwd(); } catch (Exception ignored) {}
                listener.onLog("Directorio SFTP: " + (pwd.isEmpty() ? "(default)" : pwd));

                // Try standard webOS writable paths in order (webOS 4..24)
                String[] candidates = new String[] {
                        "/media/developer/temp/alannaxuper_install.ipk",
                        "temp/alannaxuper_install.ipk",
                        "/tmp/alannaxuper_install.ipk",
                        "alannaxuper_install.ipk"
                };

                Exception lastErr = null;
                for (String cand : candidates) {
                    try {
                        listener.onProgress(50, "Subiendo paquete a la TV...");
                        listener.onLog("Probando ruta: " + cand);
                        try (FileInputStream fis = new FileInputStream(ipkFile)) {
                            sftp.put(fis, cand, new SftpProgressMonitor() {
                                long transferred = 0;
                                int lastPct = -1;
                                @Override public void init(int op, String src, String dest, long max) {}
                                @Override public boolean count(long count) {
                                    transferred += count;
                                    if (totalBytes > 0) {
                                        int pct = (int) ((transferred * 100) / totalBytes);
                                        if (pct != lastPct) {
                                            lastPct = pct;
                                            listener.onProgress(50 + (pct * 35) / 100, "Subiendo a la TV: " + pct + "%");
                                        }
                                    }
                                    return true;
                                }
                                @Override public void end() {}
                            });
                        }
                        if (cand.startsWith("/")) {
                            remotePath = cand;
                        } else if (!pwd.isEmpty()) {
                            remotePath = (pwd.endsWith("/") ? pwd : (pwd + "/")) + cand;
                        } else {
                            remotePath = "/media/developer/" + cand;
                        }
                        break;
                    } catch (Exception ex) {
                        lastErr = ex;
                        listener.onLog("Ruta " + cand + " rechazada: " + ex.getMessage());
                    }
                }
                if (remotePath == null) {
                    throw (lastErr != null) ? lastErr : new Exception("No se pudo subir el archivo por SFTP");
                }
            } finally {
                sftp.disconnect();
            }
            listener.onLog("Paquete subido correctamente a " + remotePath);

            listener.onProgress(88, "Instalando AlannaXuper en webOS...");
            String installJson = "{\"id\":\"" + APP_ID + "\",\"ipkUrl\":\"" + remotePath + "\",\"subscribe\":false}";
            String b64Install = Base64.encodeToString(installJson.getBytes(StandardCharsets.UTF_8), Base64.NO_WRAP);
            String launchJson = "{\"id\":\"" + APP_ID + "\"}";
            String b64Launch = Base64.encodeToString(launchJson.getBytes(StandardCharsets.UTF_8), Base64.NO_WRAP);

            String cmd = "OLD=$(stat -c %Y /media/developer/apps/usr/palm/applications/" + APP_ID + "/alannaxuper 2>/dev/null || echo 0); "
                    + "JSON=$(echo " + b64Install + " | base64 -d); "
                    + "luna-send-pub -n 1 luna://com.webos.appInstallService/dev/install \"$JSON\"; "
                    + "for i in 1 2 3 4 5 6 7 8 9 10 11 12; do sleep 3; "
                    + "NEW=$(stat -c %Y /media/developer/apps/usr/palm/applications/" + APP_ID + "/alannaxuper 2>/dev/null || echo 0); "
                    + "if [ \"$NEW\" != \"0\" ] && [ \"$NEW\" != \"$OLD\" ]; then echo INSTALLED_OK; sleep 3; break; fi; done; "
                    + "rm -f " + remotePath + "; "
                    + "LJSON=$(echo " + b64Launch + " | base64 -d); "
                    + "luna-send-pub -n 1 luna://com.webos.applicationManager/launch \"$LJSON\"";

            String out = execSsh(session, cmd, 55000);
            listener.onLog("Salida TV: " + out.trim());
            listener.onProgress(100, "¡AlannaXuper instalada y abierta en tu TV!");
        } finally {
            session.disconnect();
            //noinspection ResultOfMethodCallIgnored
            ipkFile.delete();
        }
    }

    public static String renewDevMode(String tvIp, String passphrase, ProgressListener listener) throws Exception {
        listener.onProgress(20, "Obteniendo llave SSH de la TV...");
        byte[] keyBytes = downloadBytes("http://" + tvIp + ":9991/webos_rsa", 6000);
        listener.onProgress(55, "Renovando sesión Developer Mode...");
        Session session = openWebOsSession(tvIp, keyBytes, passphrase);
        try {
            String cmd = "luna-send-pub -n 1 luna://com.alannaxuper.tv.service/devModeRenew '{}' 2>&1";
            String out = execSsh(session, cmd, 15000);
            listener.onProgress(100, "Renovación enviada a la TV.");
            return out.trim();
        } finally {
            session.disconnect();
        }
    }

    private static Session openWebOsSession(String tvIp, byte[] keyBytes, String passphrase) throws Exception {
        JSch jsch = new JSch();
        byte[] passBytes = (passphrase != null && !passphrase.isEmpty())
                ? passphrase.getBytes(StandardCharsets.UTF_8) : null;
        jsch.addIdentity("webos_rsa", keyBytes, null, passBytes);

        Session session = jsch.getSession("prisoner", tvIp, WEBOS_SSH_PORT);
        Properties cfg = new Properties();
        cfg.put("StrictHostKeyChecking", "no");
        cfg.put("PubkeyAcceptedAlgorithms", "ssh-rsa,rsa-sha2-512,rsa-sha2-256,ssh-ed25519");
        cfg.put("server_host_key", "ssh-rsa,rsa-sha2-512,rsa-sha2-256,ecdsa-sha2-nistp256,ssh-ed25519");
        cfg.put("kex", "diffie-hellman-group14-sha1,diffie-hellman-group14-sha256,ecdh-sha2-nistp256,curve25519-sha256");
        cfg.put("mac.s2c", "hmac-sha1,hmac-sha2-256,hmac-sha2-512");
        cfg.put("mac.c2s", "hmac-sha1,hmac-sha2-256,hmac-sha2-512");
        session.setConfig(cfg);
        session.connect(10000);
        return session;
    }

    private static String execSsh(Session session, String command, int timeoutMs) throws Exception {
        ChannelExec ch = (ChannelExec) session.openChannel("exec");
        ch.setCommand(command);
        ByteArrayOutputStream baos = new ByteArrayOutputStream();
        ch.setOutputStream(baos);
        ch.setErrStream(baos);
        ch.connect(10000);
        long end = System.currentTimeMillis() + timeoutMs;
        while (!ch.isClosed() && System.currentTimeMillis() < end) {
            Thread.sleep(200);
        }
        ch.disconnect();
        return baos.toString("UTF-8");
    }

    private static String httpGetString(String urlStr, int timeoutMs) throws Exception {
        byte[] data = downloadBytes(urlStr, timeoutMs);
        return new String(data, StandardCharsets.UTF_8);
    }

    private static byte[] downloadBytes(String urlStr, int timeoutMs) throws Exception {
        HttpURLConnection conn = openWithRedirects(urlStr, timeoutMs);
        try (InputStream is = conn.getInputStream(); ByteArrayOutputStream bos = new ByteArrayOutputStream()) {
            byte[] buf = new byte[8192];
            int n;
            while ((n = is.read(buf)) > 0) bos.write(buf, 0, n);
            return bos.toByteArray();
        } finally {
            conn.disconnect();
        }
    }

    private interface IntCallback { void onValue(int pct); }

    private static void downloadFileWithProgress(String urlStr, File dest, IntCallback cb) throws Exception {
        HttpURLConnection conn = openWithRedirects(urlStr, 30000);
        long total = conn.getContentLengthLong();
        try (InputStream is = conn.getInputStream(); FileOutputStream fos = new FileOutputStream(dest)) {
            byte[] buf = new byte[16384];
            long got = 0;
            int lastPct = -1;
            int n;
            while ((n = is.read(buf)) > 0) {
                fos.write(buf, 0, n);
                got += n;
                if (total > 0) {
                    int pct = (int) ((got * 100) / total);
                    if (pct != lastPct) {
                        lastPct = pct;
                        cb.onValue(pct);
                    }
                }
            }
        } finally {
            conn.disconnect();
        }
    }

    private static HttpURLConnection openWithRedirects(String urlStr, int timeoutMs) throws Exception {
        String current = urlStr;
        for (int i = 0; i < 6; i++) {
            HttpURLConnection conn = (HttpURLConnection) new URL(current).openConnection();
            conn.setInstanceFollowRedirects(false);
            conn.setConnectTimeout(timeoutMs);
            conn.setReadTimeout(timeoutMs);
            conn.setRequestProperty("User-Agent", "AlannaXuper-Installer/1.0");
            int code = conn.getResponseCode();
            if (code >= 300 && code < 400) {
                String loc = conn.getHeaderField("Location");
                conn.disconnect();
                if (loc == null) throw new Exception("Redirección sin destino");
                current = new URL(new URL(current), loc).toString();
                continue;
            }
            if (code < 200 || code >= 300) {
                conn.disconnect();
                throw new Exception("HTTP " + code + " en " + current);
            }
            return conn;
        }
        throw new Exception("Demasiadas redirecciones");
    }

    private static void copyUriToFile(Context ctx, Uri uri, File dest) throws Exception {
        try (InputStream is = ctx.getContentResolver().openInputStream(uri);
             FileOutputStream fos = new FileOutputStream(dest)) {
            if (is == null) throw new Exception("No se pudo abrir el archivo local");
            byte[] buf = new byte[16384];
            int n;
            while ((n = is.read(buf)) > 0) fos.write(buf, 0, n);
        }
    }
}
