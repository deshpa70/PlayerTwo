# Turn on this project's git hooks, once, at build time.
#
# Git will not let a repository install its own hooks - cloning would otherwise
# run its code - so somebody has to point git at .githooks. Doing it here means
# it happens the first time you build and you never have to think about it.
#
# The hooks themselves stay quiet: the pre-commit hook only speaks up if
# confirmation.txt looks wrong (see .githooks/pre-commit).
#
# Nothing in here can stop your project building. Every failure is swallowed:
# no git, no repository, a read-only checkout, or being unpacked somewhere
# without .githooks at all - in each case this does nothing and says nothing.

import os
import subprocess

try:
    Import("env")                                   # noqa: F821
    root = env.subst("$PROJECT_DIR")                # noqa: F821
except Exception:
    root = os.getcwd()

try:
    if (os.path.isdir(os.path.join(root, ".githooks")) and
            os.path.isdir(os.path.join(root, ".git"))):
        current = subprocess.run(
            ["git", "config", "--get", "core.hooksPath"],
            cwd=root, capture_output=True, text=True, timeout=10)
        if current.stdout.strip() != ".githooks":
            subprocess.run(["git", "config", "core.hooksPath", ".githooks"],
                           cwd=root, capture_output=True, timeout=10)
            print("Enabled this project's git hooks; "
                  "confirmation.txt will be checked before each commit.")
except Exception:
    pass                                            # never break the build


#
# Check confirmation.txt here as well as in the pre-commit hook.
#
# Graphical git clients bury hook output - VS Code hides it behind a "Show
# Command Output" button - so a student using the Source Control panel may only
# see that the commit failed. Building is the one thing everybody does and
# watches the output of, so say it here too. This never fails the build: it is
# a warning, and the hook is what actually blocks a bad commit.
#
try:
    conf = os.path.join(root, "confirmation.txt")
    if os.path.isfile(conf):
        with open(conf) as f:
            code = "".join(f.read().split())
        if code:
            problem = None
            if "onfirmation" in code or "code:" in code:
                problem = ("it still has the words from the prompt in it - "
                           "paste only the hex code")
            elif any(c not in "0123456789abcdefABCDEF" for c in code):
                problem = "it contains characters that are not hex digits"
            elif len(code) != 256:
                problem = ("it is %d characters long but should be 256" %
                           len(code))
            if problem:
                print("")
                print("  WARNING: confirmation.txt does not look like a "
                      "complete confirmation code:")
                print("  %s." % problem)
                print("  Copy the whole line after 'Confirmation code:' into "
                      "it, with no spaces")
                print("  or line breaks, or the autograder will reject your "
                      "submission.")
                print("")
except Exception:
    pass

