"""Synthetic log parser checks; run directly with Python 3."""

import importlib.util
from pathlib import Path
import unittest

SPEC = importlib.util.spec_from_file_location(
    "task_diag_summary", Path(__file__).resolve().parents[1] / "scripts" / "summarize-task-diag.py")
SUMMARY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(SUMMARY)


class SummaryTests(unittest.TestCase):
    def render(self, rows):
        output = []
        SUMMARY.summarize(rows, output.append)
        return "\n".join(output)

    def chain(self, final=2900):
        rows = ["[taskdiag] shoot shooter=123 gun=sfms:trident_dea chain=8 wall_ms=1234 triggerTs=2345"]
        for task, (delay, since) in enumerate(((600, 250), (8000, 1150), (7000, 2000), (8000, final)), 1):
            rows.append(f"[taskdiag] task_create chain=8 task={task} parent={task-1} delay_ms={delay}")
            rows.append(f"[taskdiag] task_fire chain=8 task={task} req_delay_ms={delay} elapsed_ms=900 over_ms=-7100 since_shoot_ms={since} ticks=18")
            for _ in range(2 if task == 4 else 1):
                rows.append(f"[taskdiag] shoot_once chain=8 task={task} spread_idx=0 since_shoot_ms={since}")
        return rows

    def test_ansi_complete_chain_and_gap(self):
        rows = ["unrelated"] + ["\x1b[32m[INFO] " + row + "\x1b[0m" for row in self.chain()]
        rows += ["[taskdiag] tick_gap gap_ms=101"]
        text = self.render(rows)
        self.assertIn("final=2900ms model_B=2871..2920ms within model B", text)
        self.assertIn("4 3 8000 900 -7100 2900 18", text)
        self.assertIn("tick_gap count=1 gap_ms=101", text)

    def test_above_and_below(self):
        self.assertIn("above model B delta_to_max=+180ms", self.render(self.chain(3100)))
        self.assertIn("below model B", self.render(self.chain(2800)))

    def test_partial_parallel_and_budget(self):
        rows = self.chain()[:-1]  # only one final shoot_once: incomplete
        rows += ["[taskdiag] budget exceeded chain=8", "[taskdiag] shoot_once since_shoot_ms=1"]
        text = self.render(rows)
        self.assertIn("INCOMPLETE: budget exceeded", text)
        self.assertIn("no complete trident heavy2 chain", text)
        self.assertIn("malformed=1", text)
        self.assertNotIn("final=2900ms", text)
        # Heavy1 creates both tasks at top level; it is never counted as heavy2.
        self.assertIn("no complete trident heavy2 chain", self.render([
            "[taskdiag] task_create chain=9 task=1 parent=0 delay_ms=700",
            "[taskdiag] task_create chain=9 task=2 parent=0 delay_ms=4000",
            "[taskdiag] shoot_once chain=9 task=2 since_shoot_ms=650"]))


if __name__ == "__main__":
    unittest.main()
