"""Assemble each portable directory in its build job, before any GUI launch."""
import argparse
import hashlib
import json
import os
import shutil
import tarfile
import zipfile
from pathlib import Path

OUT = Path("out")
DOCUMENTS = ["README.md", "THIRD_PARTY.md", "settings.example.json"]
NAMES = {
    "cef": "mybrowser-windows-cef-x64",
    "compact": "mybrowser-windows-compact-x64",
    "static": "mybrowser-windows-static-x64",
    "linux": "mybrowser-linux-x64",
    "android": "mybrowser-android-webview-universal",
}


def populate(target, root):
    if target == "linux":
        for source, name in [("mybrowser-linux-musl-static-x64", "mybrowser"),
                             ("mybrowser-linux-x64", "mybrowser-glibc")]:
            shutil.copyfile(OUT / source, root / name)
            (root / name).chmod(0o755)
        return """Linux x86-64 · 终端阅读版
在解压目录打开终端，运行 ./mybrowser -i https://example.org/
默认入口 mybrowser 已静态链接。访问 HTTPS 时使用系统 CA 证书。
mybrowser-glibc 是可选常规版，适用于带 libcurl 的 Ubuntu 24.04 兼容环境。
两个版本均提取 HTML 文本与链接，不执行页面脚本。
用 ./mybrowser -h 查看命令。配置在 data/，更新时保留该目录。"""
    if target == "android":
        apk, = OUT.glob("my_new_browser*.apk")
        shutil.copyfile(apk, root / apk.name)
        preview = ("这是使用临时调试证书签名的预览版，已关闭应用调试。升级前请先导出配置。若系统提示签名冲突，"
                   "请先备份，再卸载旧版并安装新版。\n") if "preview" in apk.name else ""
        return f"""Android 8+ · 系统 WebView 版
解压后在手机上点按 {apk.name} 安装。无需再解压 APK。
支持 arm64-v8a、armeabi-v7a、x86_64。
{preview}请确保系统 WebView 可用并保持更新。APK 不内置独立 Chromium。
打开菜单，点“浏览器内核”可查看当前 WebView 提供程序和版本。"""
    if target == "compact":
        keep = {"en-US.pak", "zh-CN.pak", "zh-TW.pak"}
        def filter_locales(folder, filenames):
            if Path(folder) != Path("stage/locales"):
                return set()
            if not keep.issubset(filenames):
                raise ValueError("Missing compact CEF language resources")
            return {name for name in filenames if name.endswith(".pak") and name not in keep}
        shutil.copytree("stage", root, dirs_exist_ok=True, ignore=filter_locales)
    else:
        shutil.copytree("stage", root, dirs_exist_ok=True)
    mode = ("完整网页模式，内含 Chromium、V8、CEF 运行库和资源。请保留整个目录。"
            if target in ("cef","compact") else "静态阅读版，适合阅读 HTML 文本和链接，不执行网页脚本。")
    if target == "compact":
        mode += " Compact 仅保留英语、简体中文、繁体中文的内核界面资源。网页语言不受限。"
    if target in ("cef","compact"):
        engine = json.loads((root/"ENGINE.json").read_text(encoding="utf-8"))
        if engine["origin"] != "source-build":
            raise ValueError("Expected the verified source SDK")
        mode += " 内核由本项目从源码构建。请解压至自己可写的 NTFS 目录。启动时为 Chromium 沙箱设置程序文件访问权限，配置目录不参与授权。"
        mode += "\n按 Ctrl+Shift+E → 加载本地扩展，选择 examples/reading/manifest.json，确认后重启，打开 https://example.org/ 查看蓝色标题。"
    return f"""Windows x64
完整解压到可写目录，双击 mybrowser.exe。无需安装。
{mode}
配置在 data/，更新时先关闭程序，备份并保留该目录。"""


def build(target):
    name = NAMES[target]
    version = os.environ.get("MB_TEST_VERSION") or os.environ["GITHUB_REF_NAME"]
    root = Path("portable") / name
    root.mkdir(parents=True)
    instructions = populate(target, root)
    for file in DOCUMENTS:
        shutil.copyfile(file, root / file)
    shutil.copytree("licenses", root / "licenses")
    guide = (f"My New Browser  {version}\n\n{instructions}\n\n"
             "settings.example.json 是配置示例。导入会替换现有配置，请先备份。\n"
             "操作与 WebDAV 同步方法见 README.md，依赖声明见 THIRD_PARTY.md 和 licenses/。\n")
    (root / "START-HERE.txt").write_text(guide, encoding="utf-8-sig")
    if (root / "data").exists():
        raise ValueError("A portable distribution must not contain a browser profile")
    provenance = {
        "target": target,
        "version": version,
        "repository": os.environ["GITHUB_REPOSITORY"],
        "commit": os.environ["GITHUB_SHA"],
        "run_id": os.environ["GITHUB_RUN_ID"],
        "sha256": {},
    }
    for path in sorted(root.rglob("*")):
        if path.is_file():
            with path.open("rb") as stream:
                provenance["sha256"][path.relative_to(root).as_posix()] = hashlib.file_digest(stream,"sha256").hexdigest()
    (root / "BUILDINFO.json").write_text(json.dumps(provenance,indent=2)+"\n",encoding="utf-8")
    if target == "linux":
        archive = OUT / (name + ".tar.gz")
        with tarfile.open(archive, "w:gz") as tf:
            tf.add(root, arcname=name)
    else:
        archive = OUT / (name + ".zip")
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=3) as zf:
            for file in sorted(root.rglob("*")):
                if file.is_file():
                    zf.write(file, file.relative_to(root.parent))
    print(archive, archive.stat().st_size, "bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("target", choices=NAMES)
    build(parser.parse_args().target)
