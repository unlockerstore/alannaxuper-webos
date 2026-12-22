import hashlib
import io
import json
import os
import subprocess
import tarfile
import time

ROOT = os.path.dirname(os.path.abspath(__file__))
APP_DIR = os.path.join(ROOT, "app")
SVC_DIR = os.path.join(ROOT, "service")
META_DIR = os.path.join(ROOT, "meta")
BUILD_DIR = os.path.join(ROOT, "build")
DIST_DIR = os.path.join(ROOT, "dist")

APP_ID = "com.alannaxuper.tv"
SVC_ID = APP_ID + ".service"
BIN_PATH = os.path.join(BUILD_DIR, "alannaxuper")
APPINFO_PATH = os.path.join(APP_DIR, "appinfo.json")

JS_CHECKS = [
    os.path.join(SVC_DIR, "index.js"),
    os.path.join(SVC_DIR, "magis.js"),
    os.path.join(SVC_DIR, "proxy.js"),
    os.path.join(SVC_DIR, "ffmpeg-relay.js"),
    os.path.join(SVC_DIR, "devmode.js"),
]


def win_to_wsl(path):
    p = os.path.abspath(path).replace("\\", "/")
    drive = p[0].lower()
    return f"/mnt/{drive}{p[2:]}"


def build_native_binary():
    wsl_root = win_to_wsl(ROOT)
    print(f"Building ARMv7 native binary in WSL 2 from: {wsl_root}")
    cmd = ["wsl", "-d", "Ubuntu-22.04", "--", "bash", "-c", f"cd '{wsl_root}' && make -j4"]
    res = subprocess.run(cmd)
    if res.returncode != 0:
        raise RuntimeError(f"WSL cross-compile failed (exit {res.returncode})")
    if not os.path.isfile(BIN_PATH):
        raise RuntimeError(f"Expected binary not found: {BIN_PATH}")
    print(f"Binary ready: {BIN_PATH} ({os.path.getsize(BIN_PATH)} bytes)")


def run_js_checks():
    for path in JS_CHECKS:
        res = subprocess.run(["node", "--check", path], capture_output=True, text=True)
        if res.returncode != 0:
            raise RuntimeError(f"node --check FAILED on {path}:\n{res.stderr}\n{res.stdout}")
        print(f"node --check PASS: {os.path.relpath(path, ROOT)} ({os.path.getsize(path)} bytes)")


def add_dir(tar, rel):
    dinfo = tarfile.TarInfo(rel.rstrip("/") + "/")
    dinfo.type = tarfile.DIRTYPE
    dinfo.mode = 0o755
    dinfo.uid = 0
    dinfo.gid = 0
    dinfo.uname = "root"
    dinfo.gname = "root"
    dinfo.mtime = int(time.time())
    tar.addfile(dinfo)


def add_file(tar, rel, data, mode=0o644):
    info = tarfile.TarInfo(rel)
    info.size = len(data)
    info.mode = mode
    info.uid = 0
    info.gid = 0
    info.uname = "root"
    info.gname = "root"
    info.mtime = int(time.time())
    tar.addfile(info, io.BytesIO(data))


def build_control_tar_gz():
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w:gz", format=tarfile.USTAR_FORMAT) as tar:
        raw = open(os.path.join(META_DIR, "control"), "rb").read()
        add_file(tar, "./control", raw, 0o644)
    return buf.getvalue()


def walk_add(tar, src_root, dest_prefix, exec_names):
    for d in ["usr", "usr/palm", "usr/palm/applications", "usr/palm/services"]:
        pass
    add_dir(tar, dest_prefix)
    for dirpath, dirnames, filenames in os.walk(src_root):
        dirnames.sort()
        filenames.sort()
        rel_dir = os.path.relpath(dirpath, src_root).replace("\\", "/")
        if rel_dir != ".":
            add_dir(tar, f"{dest_prefix}/{rel_dir}")
        for fn in filenames:
            full = os.path.join(dirpath, fn)
            rel = os.path.relpath(full, src_root).replace("\\", "/")
            raw = open(full, "rb").read()
            mode = 0o755 if rel in exec_names else 0o644
            add_file(tar, f"{dest_prefix}/{rel}", raw, mode)


def build_data_tar_gz():
    buf = io.BytesIO()
    app_prefix = f"usr/palm/applications/{APP_ID}"
    svc_prefix = f"usr/palm/services/{SVC_ID}"

    with tarfile.open(fileobj=buf, mode="w:gz", format=tarfile.USTAR_FORMAT) as tar:
        for d in ["usr", "usr/palm", "usr/palm/applications", "usr/palm/packages", "usr/palm/services"]:
            add_dir(tar, d)

        # packageinfo.json (required by webOS to register bundled Luna services!)
        pkg_prefix = f"usr/palm/packages/{APP_ID}"
        add_dir(tar, pkg_prefix)
        pkg_raw = open(os.path.join(META_DIR, "packageinfo.json"), "rb").read()
        add_file(tar, f"{pkg_prefix}/packageinfo.json", pkg_raw, 0o644)
        print(f"Packed {pkg_prefix}/packageinfo.json ({len(pkg_raw)} bytes)")

        # App assets
        walk_add(tar, APP_DIR, app_prefix, set())

        # Native executable (0o755!)
        bin_raw = open(BIN_PATH, "rb").read()
        add_file(tar, f"{app_prefix}/alannaxuper", bin_raw, 0o755)
        print(f"Packed {app_prefix}/alannaxuper (mode 0o755, {len(bin_raw)} bytes)")

        # Service files (ffmpeg 0o755!)
        walk_add(tar, SVC_DIR, svc_prefix, {"ffmpeg"})
        print(f"Packed {svc_prefix}/ (ffmpeg mode 0o755)")

    return buf.getvalue()


def ar_entry(name, data):
    mtime = int(time.time())
    hdr = f"{name:<16}{mtime:<12}{0:<6}{0:<6}{0o100644:<8o}{len(data):<10}`\n".encode("ascii")
    assert len(hdr) == 60
    pad = b"\n" if (len(data) % 2 == 1) else b""
    return hdr + data + pad


def main():
    os.makedirs(DIST_DIR, exist_ok=True)
    with open(APPINFO_PATH, "r", encoding="utf-8") as f:
        appinfo = json.load(f)
    version = appinfo["version"]

    build_native_binary()
    run_js_checks()

    debian_binary = open(os.path.join(META_DIR, "debian-binary"), "rb").read()
    control_gz = build_control_tar_gz()
    data_gz = build_data_tar_gz()

    out_name = f"{APP_ID}_{version}_arm.ipk"
    out_path = os.path.join(DIST_DIR, out_name)
    with open(out_path, "wb") as f:
        f.write(b"!<arch>\n")
        f.write(ar_entry("debian-binary", debian_binary))
        f.write(ar_entry("control.tar.gz", control_gz))
        f.write(ar_entry("data.tar.gz", data_gz))

    size_mb = os.path.getsize(out_path) / 1048576.0
    sha = hashlib.sha256(open(out_path, "rb").read()).hexdigest()
    print(f"Built: {out_path}")
    print(f"Size : {size_mb:.2f} MB")
    print(f"SHA256: {sha}")


if __name__ == "__main__":
    main()
