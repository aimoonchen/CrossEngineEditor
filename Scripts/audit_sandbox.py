# SPDX-License-Identifier: Apache-2.0 OR MIT
"""Compare the frozen review with a read-only Sandbox checkout. Never needed at runtime."""

import argparse
import csv
import re
import subprocess
from collections import Counter, defaultdict
from pathlib import Path
from xml.etree import ElementTree

ROOT = Path(__file__).resolve().parents[1]
REVIEW = ROOT / "Docs/SandboxReview"


def rows(name):
    with (REVIEW / name).open(encoding="utf-8-sig", newline="") as stream:
        data = csv.reader(stream)
        next(data)
        return list(data)


def compare(name, actual, expected):
    extra = Counter(actual) - Counter(expected)
    missing = Counter(expected) - Counter(actual)
    if extra or missing:
        raise ValueError(f"{name} changed: extra {list(extra)[:5]}, missing {list(missing)[:5]}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("upstream", type=Path, help="O3DE checkout")
    parser.add_argument("output", type=Path, help="Evidence directory under build/")
    args = parser.parse_args()
    editor = (args.upstream / "Code/Editor").resolve(strict=True)
    out = args.output.resolve()
    if not out.is_relative_to((ROOT / "build").resolve()):
        parser.error("Keep audit reports under the standalone build directory")
    out.mkdir(parents=True, exist_ok=True)

    def report(name, header, data):
        with (out / name).open("w", encoding="utf-8-sig", newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow(header)
            writer.writerows(data)

    paths = subprocess.check_output(["git", "ls-files", "-z"], cwd=editor).decode().split("\0")[:-1]
    compare("tracked paths", paths, [row[0].removeprefix("Code/Editor/") for row in rows("editor-files.csv")])
    manifests = [editor / f"editor_{name}files.cmake" for name in ("core_", "headers_", "lib_", "")]
    manifests += sorted(editor.glob("Platform/**/*files*.cmake"))
    manifests += sorted(editor.glob("Plugins/**/*files*.cmake"))
    owners = defaultdict(list)
    for manifest in manifests:
        body = re.search(r"set\(FILES\b(.*?)\)", manifest.read_text(encoding="utf-8-sig"), re.S)[1]
        entries = re.sub(r"#.*", "", body).split()
        name = manifest.relative_to(editor).as_posix()
        for entry in entries:
            path = (manifest.parent / entry).resolve(strict=True).relative_to(editor).as_posix()
            owners[path].append(name)
        print(f"{name}: {len(entries)}")
    report("files.csv", ["Source", "Declared by", "Same path in CEE"], (
        (path, " | ".join(owners.get(path, [])), int((ROOT / "Code/Editor" / path).is_file())) for path in paths))

    resources = []
    for path, sources in owners.items():
        if not path.endswith(".qrc"):
            continue
        for group in ElementTree.parse(editor / path).findall("qresource"):
            for element in group.findall("file"):
                url = ":/" + "/".join(filter(None, (group.get("prefix", "").strip("/"), element.get("alias", element.text))))
                source = ((editor / path).parent / element.text).resolve(strict=True).relative_to(editor.parents[1])
                dest = ROOT / source
                status = "missing" if not dest.is_file() else (
                    "identical" if dest.read_bytes() == (editor.parents[1] / source).read_bytes() else "different")
                resources.append((sources[0], path, url, element.text, source.as_posix(), status))
    reviewed = [r[:4] for r in resources if r[0] in ("editor_files.cmake", "editor_lib_files.cmake")]
    compare("QRC entries", reviewed, [tuple(row[:4]) for row in rows("resources.csv")])
    report("resources.csv", ["Manifest", "Owner", "URL", "QRC input", "Repository path", "CEE file"], resources)
    print(f"QRC: {len(reviewed)} reviewed entries, {len(set(r[2] for r in reviewed))} reviewed URLs, "
          f"{len(set(r[2] for r in resources))} URLs including editor_core and plugins")

    handlers = (editor / "Core/EditorActionsHandler.cpp").read_text(encoding="utf-8-sig")
    actions = defaultdict(list)
    for m in re.finditer(r'AddActionToMenu\(\s*EditorIdentifiers::(\w+),\s*"(o3de\.action\.[^"]+)"', handlers):
        actions[m[2]].append((m[1], str(handlers.count("\n", 0, m.start()) + 1)))
    bindings = []
    for key, refs in actions.items():
        menus, numbers = zip(*refs)
        bindings.append((key, " / ".join(menus), " / ".join(numbers)))
    compare("menu bindings", bindings, [tuple(row[:3]) for row in rows("actions.csv")])
    report("actions.csv", ["Action", "Menu", "Line"], bindings)
    print(f"{len(paths)} paths, {len(actions)} literal actions")

    registrations = []
    for path in paths:
        if not path.endswith(".cpp"):
            continue
        inside = False
        for number, line in enumerate((editor / path).read_text(encoding="utf-8-sig", errors="replace").splitlines(), 1):
            if line.startswith("void MainWindow::RegisterStdViewClasses()"):
                inside = True
            if inside and line == "}":
                inside = False
            if (inside and "Register" in line and "();" in line) or re.search(
                    r"\b(?:NotifyRegisterViews|Register(?:Custom)?ViewPane)\b", line.split("//")[0]):
                registrations.append((path, number, line.strip()))
    report("registrations.csv", ["Source", "Line", "Registration or hook"], registrations)
    print(f"{len(registrations)} registration and notification sites in {out}")


if __name__ == "__main__":
    main()
