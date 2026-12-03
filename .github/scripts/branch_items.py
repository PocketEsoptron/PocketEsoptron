# Picks the branches branch-items.yml builds item files for, and the items-*
# releases it removes, and writes them as JSON lists to $GITHUB_OUTPUT:
# build=[{"branch": ..., "tag": ...}], remove=["items-...", ...].
#
#   python branch_items.py pick       (reads the event from the environment)
#   python branch_items.py tag <branch>
#
# A pull request's push builds its branch, its closing removes the release.
# After map-index runs, a branch release made from an older map-index pack is
# built again, and when that run published a new pack, so is every branch that
# changes the code the item files are made with and has no release. A run by
# hand builds every open pull request's branch, or the one named. Every run but
# a push removes the releases no open pull request has.
# Only branches of this repository count, a fork's pull request gets nothing.

import hashlib
import json
import os
import re
import subprocess
import sys
import urllib.parse

# what the item files are made with, the same files as the exe's cache key in map-index.yml
CODE = ("src/", "third_party/", "genshin-overlay.vcxproj", "vcpkg.json")


def tag(branch):
    # the same as tools/branch_name.ps1
    name = re.sub(r"[^A-Za-z0-9._-]+", "-", branch)
    if name != branch:
        name += "-" + hashlib.sha256(branch.encode("utf-8")).hexdigest()[:8]
    return "items-" + name


def gh(*args):
    return subprocess.run(["gh", *args], check=True, capture_output=True, text=True, encoding="utf-8").stdout


def open_branches(repo):
    prs = json.loads(gh("pr", "list", "-R", repo, "--state", "open", "--limit", "500", "--json", "headRefName,isCrossRepository"))
    return sorted({pr["headRefName"] for pr in prs if not pr["isCrossRepository"]})


def releases(repo):
    found = json.loads(gh("release", "list", "-R", repo, "--limit", "1000", "--json", "tagName"))
    return {release["tagName"] for release in found if release["tagName"].startswith("items-")}


def items_json(repo, release):
    try:
        return json.loads(gh("release", "download", release, "-R", repo, "-p", "items.json", "-O", "-"))
    except (subprocess.CalledProcessError, ValueError):
        return None


# the compare lists at most 300 files, a full list counts as a change
def changes_code(repo, branch):
    compared = json.loads(gh("api", "repos/" + repo + "/compare/main..." + urllib.parse.quote(branch, safe="/")))
    files = compared.get("files", [])
    return len(files) >= 300 or any(file["filename"].startswith(CODE) for file in files)


# made from another pack than map-index's now: its last patch starts from the pack it was compared with
def behind(repo, release, main_sha):
    meta = items_json(repo, release)
    patches = meta.get("patches") if isinstance(meta, dict) else None
    return not patches or not isinstance(patches[-1], dict) or patches[-1].get("from") != main_sha


def pick():
    repo = os.environ["REPO"]
    event = os.environ["EVENT"]
    build, remove = [], []
    if event == "pull_request":
        head = os.environ["HEAD"]
        if os.environ["HEAD_REPO"] != repo:
            print("a fork's branch, nothing to build")
        elif os.environ["ACTION"] != "closed":
            build = [head]
        elif head not in open_branches(repo):
            remove = [tag(head)]
    else:
        branches = open_branches(repo)
        tags = releases(repo)
        if event == "workflow_run":
            main = items_json(repo, "map-index")
            main_sha = main.get("sha256") if isinstance(main, dict) else None
            published = isinstance(main, dict) and str(main.get("built", "")) >= os.environ["RUN_STARTED"]
            for branch in branches:
                if not main_sha:
                    break
                if tag(branch) in tags:
                    if behind(repo, tag(branch), main_sha):
                        build.append(branch)
                elif published and changes_code(repo, branch):
                    build.append(branch)
        else:
            wanted = os.environ.get("BRANCH", "")
            if wanted and wanted not in branches:
                sys.exit("branch items: " + wanted + " has no open pull request from this repository")
            build = [wanted] if wanted else branches
        remove = sorted(tags - {tag(branch) for branch in branches})
    out = {"build": [{"branch": branch, "tag": tag(branch)} for branch in build], "remove": remove}
    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as file:
        for key, value in out.items():
            file.write(key + "=" + json.dumps(value, separators=(",", ":")) + "\n")
    print("branch items: " + json.dumps(out))


if len(sys.argv) == 2 and sys.argv[1] == "pick":
    pick()
elif len(sys.argv) == 3 and sys.argv[1] == "tag":
    print(tag(sys.argv[2]))
else:
    sys.exit("usage: branch_items.py pick | tag <branch>")
