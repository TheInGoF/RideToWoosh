# PlatformIO pre-build step: refresh the embedded web UI (see embed_web.py).
import subprocess
import sys
from os.path import join

Import("env")  # noqa: F821 - provided by PlatformIO

subprocess.check_call([sys.executable, join(env["PROJECT_DIR"], "tools", "embed_web.py")])  # noqa: F821
