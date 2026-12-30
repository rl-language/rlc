"""
Packages rlc-lsp.js and rlc-lsp.wasm, which build.py installs in rlc-wasm. They
are the same on every system, so there is only one wheel:

    ninja -C rlc-wasm pip_package
"""

import os
import re
import shutil

from setuptools import setup
from setuptools.command.build_py import build_py

HERE = os.path.dirname(os.path.abspath(__file__))
RLC = os.path.join(HERE, "..", "..", "..")
# pip_package says where it installed them
BUILT = os.environ.get(
    "RLC_LSP_WASM_DIR",
    os.path.join(RLC, "..", "rlc-wasm", "install", "lib", "rlc", "wasm"),
)
PACKAGE = "rl_language_lsp_wasm"


def read_version():
    """The version of the compiler, so that it is only written once."""
    with open(os.path.join(RLC, "python", "setup.py")) as file:
        return re.search(r'^version\s*=\s*"(.+)"', file.read(), re.MULTILINE).group(1)


class BuildWithServer(build_py):
    def run(self):
        super().run()
        for name in ["rlc-lsp.js", "rlc-lsp.wasm"]:
            shutil.copy(
                os.path.join(BUILT, name), os.path.join(self.build_lib, PACKAGE, name)
            )


setup(
    name=PACKAGE,
    version=read_version(),
    description="The language server of Rulebook, compiled to WebAssembly for web pages",
    author="Massimo Fioravanti",
    author_email="massimo.fioravanti@polimi.it",
    packages=[PACKAGE],
    cmdclass={"build_py": BuildWithServer},
    python_requires=">=3.8",
    classifiers=[
        "Programming Language :: Python :: 3",
        "License :: OSI Approved :: Apache Software License",
        "Operating System :: OS Independent",
        "Intended Audience :: Developers",
        "Natural Language :: English",
        "Topic :: Software Development :: Libraries",
    ],
)
