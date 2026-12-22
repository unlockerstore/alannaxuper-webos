package com.alannaxuper.installer;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.widget.Button;
import android.widget.EditText;
import android.widget.ProgressBar;
import android.widget.TextView;

public class MainActivity extends Activity {

    private static final int REQ_PICK_IPK = 101;
    private static final String PREFS = "ax_installer_prefs";

    private TextView tvReleaseVersion, tvReleaseNotes, tvSourceLabel, tvStatus, tvLog;
    private EditText etTvIp, etPassphrase;
    private Button btnPickIpk, btnUseGithub, btnScanTv, btnInstall, btnRenewDev;
    private ProgressBar progressBar;

    private final Handler mainHandler = new Handler(Looper.getMainLooper());
    private WebOsInstaller.ReleaseInfo latestRelease = null;
    private Uri localIpkUri = null;
    private boolean busy = false;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);

        tvReleaseVersion = findViewById(R.id.tvReleaseVersion);
        tvReleaseNotes = findViewById(R.id.tvReleaseNotes);
        tvSourceLabel = findViewById(R.id.tvSourceLabel);
        tvStatus = findViewById(R.id.tvStatus);
        tvLog = findViewById(R.id.tvLog);
        etTvIp = findViewById(R.id.etTvIp);
        etPassphrase = findViewById(R.id.etPassphrase);
        btnPickIpk = findViewById(R.id.btnPickIpk);
        btnUseGithub = findViewById(R.id.btnUseGithub);
        btnScanTv = findViewById(R.id.btnScanTv);
        btnInstall = findViewById(R.id.btnInstall);
        btnRenewDev = findViewById(R.id.btnRenewDev);
        progressBar = findViewById(R.id.progressBar);

        SharedPreferences sp = getSharedPreferences(PREFS, MODE_PRIVATE);
        etTvIp.setText(sp.getString("tv_ip", ""));
        etPassphrase.setText(sp.getString("passphrase", ""));

        btnPickIpk.setOnClickListener(v -> {
            Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("*/*");
            startActivityForResult(i, REQ_PICK_IPK);
        });

        btnUseGithub.setOnClickListener(v -> {
            localIpkUri = null;
            tvSourceLabel.setText("Origen: GitHub Releases (automático)");
            loadReleaseFromGithub();
        });

        btnScanTv.setOnClickListener(v -> scanForTv());
        btnInstall.setOnClickListener(v -> startInstall());
        btnRenewDev.setOnClickListener(v -> startRenew());

        loadReleaseFromGithub();
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_PICK_IPK && resultCode == RESULT_OK && data != null && data.getData() != null) {
            localIpkUri = data.getData();
            tvSourceLabel.setText("Origen: Archivo local (" + localIpkUri.getLastPathSegment() + ")");
            appendLog("Seleccionado .ipk local.");
        }
    }

    private void loadReleaseFromGithub() {
        tvReleaseVersion.setText("Consultando GitHub...");
        new Thread(() -> {
            try {
                WebOsInstaller.ReleaseInfo info = WebOsInstaller.fetchLatestRelease();
                latestRelease = info;
                mainHandler.post(() -> {
                    tvReleaseVersion.setText("AlannaXuper v" + info.version + "  (" + info.releaseDate + ")");
                    tvReleaseNotes.setText(info.changelog);
                });
            } catch (Exception e) {
                mainHandler.post(() -> {
                    tvReleaseVersion.setText("No se pudo consultar GitHub");
                    tvReleaseNotes.setText(e.getMessage());
                });
            }
        }).start();
    }

    private void scanForTv() {
        if (busy) return;
        setBusy(true, "Buscando TV LG en tu Wi-Fi...");
        new Thread(() -> {
            String ip = WebOsInstaller.scanLocalTvIp(makeListener());
            mainHandler.post(() -> {
                if (ip != null) {
                    etTvIp.setText(ip);
                    tvStatus.setText("¡TV LG encontrada en " + ip + "!");
                    appendLog("TV detectada en " + ip + ":9922");
                } else {
                    tvStatus.setText("No se encontró TV con Modo Dev activo (puerto 9922).");
                }
                setBusy(false, null);
            });
        }).start();
    }

    private void startInstall() {
        if (busy) return;
        String ip = etTvIp.getText().toString().trim();
        String pass = etPassphrase.getText().toString().trim();
        if (ip.isEmpty()) {
            tvStatus.setText("Escribe la IP de la TV o pulsa 'Buscar TV'.");
            return;
        }
        if (localIpkUri == null && (latestRelease == null || latestRelease.ipkUrl.isEmpty())) {
            tvStatus.setText("Aún no se cargó la URL de GitHub. Pulsa 'Usar GitHub' o elige un .ipk local.");
            return;
        }
        saveCreds(ip, pass);
        tvLog.setText("");
        setBusy(true, "Iniciando instalación...");
        String url = (latestRelease != null) ? latestRelease.ipkUrl : "";
        new Thread(() -> {
            try {
                WebOsInstaller.installToTv(this, ip, pass, url, localIpkUri, makeListener());
                mainHandler.post(() -> setBusy(false, null));
            } catch (Exception e) {
                mainHandler.post(() -> {
                    tvStatus.setText("Error: " + e.getMessage());
                    appendLog("ERROR: " + e.getMessage());
                    setBusy(false, null);
                });
            }
        }).start();
    }

    private void startRenew() {
        if (busy) return;
        String ip = etTvIp.getText().toString().trim();
        String pass = etPassphrase.getText().toString().trim();
        if (ip.isEmpty()) {
            tvStatus.setText("Escribe la IP de la TV primero.");
            return;
        }
        saveCreds(ip, pass);
        setBusy(true, "Renovando Modo Desarrollador...");
        new Thread(() -> {
            try {
                String out = WebOsInstaller.renewDevMode(ip, pass, makeListener());
                mainHandler.post(() -> {
                    appendLog("Renovación: " + out);
                    setBusy(false, null);
                });
            } catch (Exception e) {
                mainHandler.post(() -> {
                    tvStatus.setText("Error renovando: " + e.getMessage());
                    appendLog("ERROR: " + e.getMessage());
                    setBusy(false, null);
                });
            }
        }).start();
    }

    private void saveCreds(String ip, String pass) {
        getSharedPreferences(PREFS, MODE_PRIVATE)
                .edit()
                .putString("tv_ip", ip)
                .putString("passphrase", pass)
                .apply();
    }

    private void setBusy(boolean b, String status) {
        busy = b;
        btnInstall.setEnabled(!b);
        btnScanTv.setEnabled(!b);
        btnRenewDev.setEnabled(!b);
        if (status != null) tvStatus.setText(status);
    }

    private void appendLog(String line) {
        String cur = tvLog.getText().toString();
        tvLog.setText(cur.isEmpty() ? line : (cur + "\n" + line));
    }

    private WebOsInstaller.ProgressListener makeListener() {
        return new WebOsInstaller.ProgressListener() {
            @Override
            public void onProgress(int percent, String status) {
                mainHandler.post(() -> {
                    progressBar.setProgress(percent);
                    tvStatus.setText(status);
                });
            }
            @Override
            public void onLog(String line) {
                mainHandler.post(() -> appendLog(line));
            }
        };
    }
}
