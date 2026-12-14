"""Validate version metadata and package the CMake install tree using only Python 3."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

NUMBER = r"(?:0|[1-9][0-9]*)"
TRIPLETS = {
    "windows-x64": "x64-windows-static",
    "linux-x64": "x64-linux",
    "macos-arm64": "arm64-osx",
}


def metadata():
    version = Path("VERSION").read_text(encoding="utf-8").strip()
    if not re.fullmatch(rf"{NUMBER}\.{NUMBER}\.{NUMBER}", version):
        raise SystemExit("Expected a stable SemVer version in VERSION")
    if os.getenv("GITHUB_REF_TYPE") == "tag" and os.getenv("GITHUB_REF_NAME") != "v" + version:
        raise SystemExit("Tag does not match VERSION")
    changelog = Path("CHANGELOG.md").read_text(encoding="utf-8")
    entries = re.split(r"(?m)^## ", changelog)[1:]
    if not entries or not entries[0].startswith(f"[{version}] - "):
        raise SystemExit("Put the current release first in CHANGELOG.md")
    notes = entries[0].partition("\n")[2].strip()
    if not notes or not any(line.startswith("- ") for line in notes.splitlines()):
        raise SystemExit("Release notes are missing")
    manifest = json.loads(Path("vcpkg.json").read_text(encoding="utf-8"))
    baseline = manifest["builtin-baseline"]
    if not re.fullmatch(r"[0-9a-f]{40}", baseline):
        raise SystemExit("vcpkg must use a pinned registry baseline")
    return version, notes, baseline


def package(platform, version):
    triplet = TRIPLETS[platform]
    installed = Path("build/vcpkg_installed")
    stage = Path("build/stage")
    binary = stage / "bin" / ("weather.exe" if platform == "windows-x64" else "weather")
    observed = subprocess.check_output([str(binary.resolve()), "--version"], text=True).strip()
    if observed != version:
        raise SystemExit("Executable version mismatch")
    for name in ("README.md", "CHANGELOG.md", "VERSION", "vcpkg.json"):
        shutil.copyfile(name, stage / name)
    for license_file in (installed / triplet / "share").glob("*/copyright"):
        dest = stage / "licenses" / (license_file.parent.name + ".txt")
        dest.parent.mkdir(exist_ok=True)
        shutil.copyfile(license_file, dest)
    if not (stage / "licenses/cpr.txt").is_file():
        raise SystemExit("Missing dependency licenses")
    shutil.copyfile(installed / "vcpkg/status", stage / "dependencies.txt")
    output = Path("dist")
    output.mkdir(exist_ok=True)
    archive = output / f"OpenWeatherPlace-v{version}-{platform}"
    print(shutil.make_archive(str(archive), "zip" if platform == "windows-x64" else "gztar", stage))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--package", choices=TRIPLETS)
    args = parser.parse_args()
    version, notes, baseline = metadata()
    if args.package:
        package(args.package, version)
    else:
        print(f"OpenWeatherPlace {version} | vcpkg {baseline}")
        if "GITHUB_OUTPUT" in os.environ:
            with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as out:
                out.write(f"baseline={baseline}\nversion={version}\n")
            Path("RELEASE.md").write_text(notes + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
