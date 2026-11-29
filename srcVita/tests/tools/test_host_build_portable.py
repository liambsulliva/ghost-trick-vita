import glob
import os
import re
import sys
import unittest

SRC_VITA_FOLDER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(SRC_VITA_FOLDER, "tools"))

import set_up_game

HOST_MAKEFILES = (os.path.join(SRC_VITA_FOLDER, "Makefile"), os.path.join(SRC_VITA_FOLDER, "tools", "assets", "Makefile"))
VITA_LINK = "$(LDFLAGS) $(LIBS)"


def recipe_lines(path):
    with open(path) as makefile:
        return [line.strip() for line in makefile if line.startswith("\t")]


class HostBuildPortableTest(unittest.TestCase):
    """The setup is tested on macOS, which forgives what Linux does not (issues 2, 3 and 4)."""

    def test_every_host_link_names_libm(self):
        for path in HOST_MAKEFILES:
            for line in recipe_lines(path):
                is_compiler = re.match(r"\$\((HOST_)?CC\)", line)
                is_link = is_compiler and " -c " not in line and VITA_LINK not in line
                if is_link:
                    self.assertIn("LDLIBS)", line, "%s links without libm: %s" % (path, line))

    def test_every_host_makefile_turns_the_leak_check_off(self):
        for path in HOST_MAKEFILES:
            with open(path) as makefile:
                self.assertRegex(makefile.read(), r"(?m)^export ASAN_OPTIONS \?= detect_leaks=0$", path)

    def test_the_setup_checks_every_command_the_converter_runs(self):
        run = re.compile(r"subprocess\.(?:run|Popen|check_output|call)\(\[\s*\"([^\"]+)\"")
        commands = set()
        for path in glob.glob(os.path.join(SRC_VITA_FOLDER, "tools", "assets", "*.py")) + [set_up_game.__file__]:
            with open(path) as source:
                commands.update(run.findall(source.read()))
        self.assertTrue(commands)
        self.assertEqual(commands - set(set_up_game.COMMANDS), set())


if __name__ == "__main__":
    unittest.main()
