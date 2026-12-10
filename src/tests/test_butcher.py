"""Host tests of BUTCHER's recorder, trimming and pages: builds tests/butcher_host_test.cpp with the computer's C++ compiler and its
sanitizers, and the base's own painting helpers, and runs it. Run from the root of this repository:

    OPEN_FIELD=/path/to/open-field sh tests/run.sh

BUTCHER_PICTURES=<folder> in the environment writes the page's pictures there. These tests check arithmetic and state
on the computer only; they prove nothing about the OP-1 Field."""

import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
OPEN_FIELD = os.environ.get("OPEN_FIELD", "")                 # an open-field checkout (BUILDING.md)
MODULE = os.path.join(OPEN_FIELD, "module")
PAINT = os.path.join(MODULE, "build_r6b_paint.cpp")
COMPILER = next((shutil.which(name) for name in ("c++", "clang++", "g++") if shutil.which(name)), None)
FLAGS = ["-std=c++11", "-Wall", "-Wextra", "-Werror", "-O2", "-fsanitize=address,undefined", "-fno-sanitize-recover=all"]


@unittest.skipUnless(COMPILER, "needs a C++ compiler for the computer (c++, clang++ or g++)")
class TheProbe(unittest.TestCase):
    def test_the_host_tests_pass(self):
        with tempfile.TemporaryDirectory() as out:
            paint, binary = os.path.join(out, "paint.o"), os.path.join(out, "test")
            for command in (
                [COMPILER] + FLAGS + ["-fno-sanitize=shift-base", "-DOP1F_HOST", "-I", HERE, "-include",
                                      os.path.join(HERE, "host_paint_pre.h"), "-c", PAINT, "-o", paint],
                [COMPILER] + FLAGS + ["-I", MODULE, os.path.join(HERE, "butcher_host_test.cpp"), paint, "-o", binary]):
                done = subprocess.run(command, capture_output=True, text=True)
                self.assertEqual(done.returncode, 0, done.stderr[-3000:])
            run = subprocess.run([binary], capture_output=True, text=True, timeout=600)
            self.assertEqual(run.returncode, 0, run.stdout[-3000:] + run.stderr[-3000:])
            print(run.stdout.strip())


ROOT = OPEN_FIELD
SOURCES = os.path.join(HERE, "..")
TOOL = os.path.join(ROOT, "tools", "pack_build.py")


@unittest.skipUnless(os.path.exists(os.path.join(ROOT, "open-xy", "local", "toolchain", "bin")), "needs the Blackfin toolchain")
class TheCompiledPack(unittest.TestCase):
    """The loader leaves a pack out that needs a name nobody offers. Pack 5 did: a division by 10 had become a call of
    the compiler's own library, which no pack links. The computer's build cannot show that; the compiled pack does."""

    def names(self, pack, line):
        done = subprocess.run([sys.executable, "-I", TOOL, "check", "--pack", pack], capture_output=True, text=True, cwd=ROOT)
        self.assertEqual(done.returncode, 0, done.stderr[-2000:])
        found = [l for l in done.stdout.splitlines() if l.startswith(line + ": ")]
        return set(name.strip() for name in found[0][len(line) + 2:].split(","))

    def test_the_base_offers_every_name_it_needs(self):
        with tempfile.TemporaryDirectory() as out:
            pack = os.path.join(out, "butcher.pack")
            with open(os.path.join(SOURCES, "recipe.json")) as f:
                recipe = json.load(f)
            recipe["sources"] = [os.path.abspath(os.path.join(SOURCES, name)) for name in ("butcher.cpp", "butcher_card.s")]
            path = os.path.join(out, "recipe.json")
            with open(path, "w") as f:
                json.dump(recipe, f)
            done = subprocess.run([sys.executable, "-I", TOOL, "build3", "--recipe", path, "--profile",
                                   "profiles/op1f-1.7.3.json", "--out", pack], capture_output=True, text=True, cwd=ROOT)
            self.assertEqual(done.returncode, 0, done.stderr[-3000:])
            missing = self.names(pack, "wants") - self.names(os.path.join(ROOT, "builder", "base.pack"), "offers")
            self.assertEqual(missing, set(), "names the base does not offer: the loader would leave the pack out")


if __name__ == "__main__":
    unittest.main()
