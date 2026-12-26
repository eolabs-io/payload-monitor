"""docs/requirements.md must name real tests and board checks."""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
TEST = re.compile(r"(?:static void|def) (test_\w+)\(")


def rows(text, prefix):
    """The table rows whose first cell is an id such as R-01, as (id, the rest)."""
    return re.findall(r"^\| (%s-\d+) \|(.*)\|$" % prefix, text, re.MULTILINE)


def existing_tests():
    return {"%s::%s" % (file.stem, name)
            for file in (ROOT / "tests").rglob("test_*") if file.suffix in (".cpp", ".py")
            for name in TEST.findall(file.read_text())}


class RequirementsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        text = (ROOT / "docs/requirements.md").read_text()
        cls.requirements = rows(text, "R")
        cls.checks = rows(text, "B")

    def test_ids_count_up_without_gaps(self):
        for prefix, found in (("R", self.requirements), ("B", self.checks)):
            self.assertEqual(["%s-%02d" % (prefix, n + 1) for n in range(len(found))], [row[0] for row in found])
            self.assertTrue(found)

    def test_every_named_test_exists(self):
        named = {test for _, rest in self.requirements for test in re.findall(r"`(\w+::\w+)`", rest)}
        self.assertEqual(set(), named - existing_tests())
        self.assertTrue(named)

    def test_every_requirement_has_a_test_or_a_board_check(self):
        for requirement, rest in self.requirements:
            self.assertRegex(rest, r"::|\bB-\d+", requirement)

    def test_board_checks_and_requirements_name_each_other(self):
        named = {check for _, rest in self.requirements for check in re.findall(r"\bB-\d+", rest)}
        self.assertEqual({check for check, _ in self.checks}, named)


if __name__ == "__main__":
    unittest.main()
