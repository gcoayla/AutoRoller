import re

import click
from platformio.test.result import TestCase, TestStatus
from platformio.test.runners.base import TestRunnerBase


class CustomTestRunner(TestRunnerBase):
    """Minimal PlatformIO custom test runner for standalone C++ test_native.cpp."""

    def on_testing_line_output(self, line):
        click.echo(line, nl=False)
        stripped = line.strip()
        if stripped.startswith("FAIL "):
            self.test_suite.add_case(
                TestCase(name=stripped, status=TestStatus.FAILED, message=stripped)
            )
            return
        m = re.match(r"ALL (\d+) CHECKS PASSED", stripped)
        if m:
            self.test_suite.add_case(
                TestCase(name=f"{m.group(1)} checks", status=TestStatus.PASSED)
            )
