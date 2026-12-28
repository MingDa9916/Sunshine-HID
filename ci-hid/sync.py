"""Prepare a fast-forward candidate without granting upstream code write access."""
import datetime
import json
import os
from pathlib import Path
import re
import subprocess as sp
import tempfile

OFFICIAL = "SunshineStream/Sunshine"
FORK = "MingDa9916/Sunshine-HID"
STATE = Path("ci-hid/base.json")


def git(*args, **kw):
    """Run Git with stderr visible for Actions diagnostics."""
    return sp.check_output(["git", *args], **kw).decode().strip()


def api(path):
    """Use the GitHub API with the read-only workflow token."""
    return json.loads(sp.check_output(["gh", "api", "repos/" + path]))


def number(tag):
    """Accept only stable, numeric Sunshine tags."""
    if not re.fullmatch(r"v[0-9]{4}\.[0-9]{1,4}\.[0-9]{1,9}", tag):
        raise ValueError("Unexpected release tag")
    return tuple(map(int, tag[1:].split(".")))


def next_version(last):
    """Keep fork versions increasing even for multiple releases on one day."""
    now = datetime.datetime.now(datetime.timezone.utc)
    date = (now.year, now.month * 100 + now.day)
    old = number(last)
    if date < old[:2]:
        raise ValueError("System date precedes the published version")
    return f"v{date[0]}.{date[1]}.{old[2] + 1 if date == old[:2] else 1}"


def normalized(commit):
    """Keep our workflow and README independent. Preserve upstream docs and gitlinks."""
    with tempfile.TemporaryDirectory() as d:
        env = dict(os.environ, GIT_INDEX_FILE=d + "/index")
        entries = []
        for record in sp.check_output(["git", "ls-tree", "-rz", commit]).split(b"\0"):
            if not record:
                continue
            meta, path = record.split(b"\t", 1)
            if path.startswith(b".github/"):
                continue
            if path.startswith(b"ci-hid/") or path == b"README.upstream.md":
                raise ValueError("Upstream path collides with the release tooling")
            if path == b"README.md":
                path = b"README.upstream.md"
            entries.append(meta + b"\t" + path + b"\0")
        git("update-index", "-z", "--index-info", env=env, input=b"".join(entries))
        return git("commit-tree", git("write-tree", env=env), "-m", "Upstream " + commit)


def merge(base, target):
    """Require a clean three-way merge and retain every local edit in overlapping files."""
    old, new = normalized(base), normalized(target)
    result = sp.run(["git", "merge-tree", "--write-tree", "--merge-base=" + old,
                     "HEAD", new], stdout=sp.PIPE, text=True)
    if result.returncode:
        print(result.stdout.replace("::", ": :"))
        raise RuntimeError("Merge conflict. Main and Releases are unchanged.")
    tree = result.stdout.splitlines()[0]
    # Only accept overlaps when all downstream hunks remain, including deletions.
    def changed(a, b):
        return set(git("diff", "--name-only", "--no-renames", a, b).splitlines())
    def edits(a, b, path):
        diff = sp.check_output(["git", "diff", "-U0", "--no-renames", "--no-color",
                                "--binary", a, b, "--", path])
        return [s for s in diff.splitlines() if s.startswith((b"+", b"-"))
                and not s.startswith((b"+++ ", b"--- "))]
    for path in changed(old, "HEAD") & changed(old, new):
        local = edits(old, "HEAD", path)
        if not local or local != edits(new, tree, path):
            raise RuntimeError("Review overlapping customization in " + path)
    if changed("HEAD", tree) & {".gitmodules", "AGENTS.md"}:
        raise RuntimeError("Review changes to submodules or repository instructions")
    return tree


def plan():
    """Ignore older official releases, stop on divergence and test without publishing."""
    state = json.loads(STATE.read_text())
    base = state["commit"]
    if not re.fullmatch("[0-9a-f]{40}", base):
        raise ValueError("Invalid baseline")
    current = api(FORK + "/releases/latest")["tag_name"]
    upstream = api(OFFICIAL + "/releases/latest")
    tag = upstream["tag_name"]
    number(tag)
    if upstream["draft"] or upstream["prerelease"]:
        raise ValueError("Expected a public stable release")
    target = api(OFFICIAL + "/commits/" + tag)["sha"]
    if not re.fullmatch("[0-9a-f]{40}", target):
        raise ValueError("Invalid upstream commit")
    status = api(f"{OFFICIAL}/compare/{base}...{target}?per_page=1")["status"]
    print(f"Official {tag} ({target}) vs {base}: {status}. Current HID {current}", flush=True)
    if status not in ("ahead", "identical", "behind"):
        raise RuntimeError("Diverged upstream. Manual review required.")
    version = state["version"]
    ref = git("rev-parse", "HEAD")
    if number(version) < number(current):
        raise RuntimeError("Main is older than the published release")
    pending = number(version) > number(current)
    update = not pending and status == "ahead"
    manual = os.environ["GITHUB_EVENT_NAME"] == "workflow_dispatch"
    if pending:
        # Resume only the exact tested commit if publishing failed after the push.
        if git("log", "-1", "--format=%s") != f"Sync Sunshine {state['tag']} for HID {version}":
            raise RuntimeError("Incomplete release requires review")
        tag, target = state["tag"], base
        number(tag)
    elif update or manual:
        for sha in sorted({base, target if update else base}):
            git("fetch", "--no-tags", "--depth=1", f"https://github.com/{OFFICIAL}.git", sha)
        tree = merge(base, target if update else base)
        if not update:
            if tree != git("rev-parse", "HEAD^{tree}"):
                raise RuntimeError("No-op merge changed the source")
            print("Baseline merge verified. No downgrade.")
        else:
            version = next_version(current)
            git("read-tree", tree)
            data = dict(commit=target, version=version, tag=tag)
            STATE.write_text(json.dumps(data, indent=2) + "\n")
            git("add", "--", str(STATE))
            ref = git("commit-tree", git("write-tree"), "-p", "HEAD", "-m",
                      f"Sync Sunshine {tag} for HID {version}")
    build = bool(update or pending or manual)
    publish = bool((update or pending) and not manual)
    if build:
        git("update-ref", "refs/heads/hid-candidate", ref)
        git("bundle", "create", os.environ["RUNNER_TEMP"] + "/source.bundle",
            "refs/heads/hid-candidate")
    outputs = dict(build=str(build).lower(), publish=str(publish).lower(), sha=ref,
                   version=version, upstream=tag, status=status)
    with open(os.environ["GITHUB_OUTPUT"], "a") as out:
        for key, value in outputs.items():
            print(f"{key}={value}", file=out)
    with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as summary:
        print(f"Official **{tag}** vs base `{base[:12]}` → **{status}**. "
              f"HID **{version}** · build {build} · publish {publish}.", file=summary)


if __name__ == "__main__":
    plan()
