"""Exercise the real merge on disposable Git objects, including a conflict."""
import os
from pathlib import Path
import tempfile
from sync import git, merge


def commit(text, name):
    """Create a minimal isolated tree."""
    Path("feature").write_text(text)
    git("add", ".")
    git("commit", "-qm", name)
    return git("rev-parse", "HEAD")


def test_merge():
    """Preserve the local edit, accept non-overlapping updates, and reject conflicts."""
    git("init", "-q", "-b", "upstream")
    git("config", "user.name", "CI")
    git("config", "user.email", "ci@example.invalid")
    Path(".github/workflows").mkdir(parents=True)
    Path(".github/workflows/sample.yml").write_text("upstream")
    Path("README.md").write_text("old")
    shared = "\n1\n2\n3\n4\n5\n6\n7\n8\n"
    old = commit("base" + shared + "old", "base")
    Path("README.md").write_text("new")
    new = commit("base" + shared + "new", "next")
    conflict = commit("upstream" + shared + "new", "conflict")
    git("switch", "-q", "-c", "fork", old)
    Path("README.md").rename("README.upstream.md")
    Path("README.md").write_text("local")
    Path(".github/workflows/sample.yml").write_text("local")
    head = commit("HID" + shared + "old", "ours")
    tree = merge(old, new)
    assert git("show", tree + ":feature") == "HID" + shared + "new"
    assert git("show", tree + ":README.md") == "local"
    assert git("show", tree + ":README.upstream.md") == "new"
    assert git("show", tree + ":.github/workflows/sample.yml") == "local"
    try:
        merge(old, conflict)
    except RuntimeError as e:
        assert "Merge conflict" in str(e)
    else:
        raise AssertionError("conflicting change accepted")
    assert git("rev-parse", "HEAD") == head
    print("Upstream merge, workflow isolation and conflict rejection passed")


if __name__ == "__main__":
    root = Path.cwd()
    with tempfile.TemporaryDirectory() as tmp:
        os.chdir(tmp)
        try:
            test_merge()
        finally:
            os.chdir(root)
