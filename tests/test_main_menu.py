"""在仓库根目录编译 build/course-design 后，运行 python tests/test_main_menu.py。"""

import os
from pathlib import Path
import subprocess
import unittest
import tempfile


program = Path(__file__).resolve().parents[1] / "build" / "course-design"
if os.name == "nt":
    program = program.with_suffix(".exe")

# 每个元素代表一行输入，空字符串代表直接回车。
add = ["2", "11", "2026-12-18", "3", "C++ 习题册", "39.90", "1"]
lunch = ["2", "1", "2026-12-07", "餐饮", "食堂午饭", "18.50", "校园卡"]
dinner = ["2", "4", "2026-12-07", "餐饮", "食堂晚饭", "18.50", "校园卡"]
breakfast = ["2", "9", "2027-01-01", "餐饮", "早饭", "8.00", "校园卡"]


def bill_ids(output):
    ids = []
    for line in output.splitlines():
        number, separator, _ = line.partition("|")
        if separator and number.strip().isdigit():
            ids.append(int(number))
    return ids


class MainMenuTest(unittest.TestCase):
    def run_menu(self, lines, status=0, start=''):
        result = subprocess.run(
            [str(program)], input="".join(line + "\n" for line in [str(start)] + lines),
            capture_output=True, encoding="utf-8", timeout=5,
        )
        self.assertEqual(result.returncode, status, result.stdout + result.stderr)
        return result.stdout

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.file = self.folder / '食堂 12.tsv'
        self.record = "1\t2026-12-07\t餐饮\t食堂 午饭\t18.50\t校园卡\n"
        self.file.write_text(self.record, encoding="utf-8")

    def test_startup_retry(self):
        out = self.run_menu(['"' + str(self.file) + '"', '1', '0'], start=self.folder / 'missing')
        self.assertIn("打开失败", out)
        self.assertIn("食堂 午饭", out)
        self.assertNotIn("账单尚未保存", out)

    def test_save_empty_and_reload(self):
        out = self.run_menu(["4","1","1","0","0","9","","10",str(self.file),"1","0"], start=self.file)
        self.assertEqual(out.count("账单尚未保存"), 1)
        self.assertIn("账本为空", out)
        self.assertEqual(self.file.read_bytes(), b"")

    def test_delete_last_then_cancel_switch(self):
        out = self.run_menu(["4","1","1","10",str(self.file),"0","1","0","1"], start=self.file)
        self.assertEqual(out.count("账单尚未保存"), 2)
        self.assertIn("账本为空", out)
        self.assertEqual(self.file.read_text(encoding="utf-8"), self.record)

    def test_failed_load_preserves_path_and_unsaved(self):
        bad = self.folder / "invalid.txt"
        bad.write_text(self.record*2,encoding="utf-8")
        out = self.run_menu(add + ["10",str(bad),"1","1","0","2",""],start=self.file)
        self.assertIn("第 2 行",out)
        self.assertEqual(bill_ids(out),[1,11])
        self.assertEqual(out.count("账单尚未保存"),2)
        self.assertIn("习题册",self.file.read_text(encoding="utf-8"))

    def test_failed_save_blocks_switch_and_exit(self):
        bad = str(self.folder / "absent" / "ledger.txt")
        out = self.run_menu(add + ["10",str(self.file),"2",bad,"0","2",bad,"1","0","1"])
        self.assertEqual(out.count("保存失败"),2)
        self.assertEqual(bill_ids(out),[11])
        self.assertEqual(self.file.read_text(encoding="utf-8"), self.record)

    def test_overwrite_requires_consent(self):
        out = self.run_menu(add + ["9",str(self.file),"0","0","1"])
        self.assertIn("确认覆盖",out)
        self.assertEqual(self.file.read_text(encoding="utf-8"), self.record)
        self.run_menu(add + ["9",str(self.file),"1","0"])
        self.assertEqual(bill_ids(self.run_menu(["1","0"],start=self.file)), [11])

    def test_save_before_switch(self):
        path = self.folder / 'new.txt'
        out = self.run_menu(add+["10",str(self.file),"2",str(path),"1","0"])
        self.assertEqual(bill_ids(out),[1])
        self.assertEqual(bill_ids(self.run_menu(["1","0"],start=path)),[11])

    def test_round_trip(self):
        path = self.folder / 'other.tsv'
        out = self.run_menu(add+dinner+["3","11","4","12.30","4","4","1",
            "5","2","习题","6","3","1","7","2","2026-12","8","2026-12","30",
            "9",str(path),"10",str(path),"1","L","1","0"],start=self.file)
        self.assertIn("支出合计 30.80 元",out)
        self.assertIn("已超支 0.80 元",out)
        self.assertIn("保存成功",out)
        self.assertIn("找到 食堂 午饭",out)
        self.assertEqual(bill_ids(self.run_menu(["1","0"],start=path)),[11,1])
        self.assertEqual(self.file.read_text(encoding="utf-8"),self.record)

    def test_retry(self):
        out = self.run_menu(["2x", "11", "", "-1", "1", "0"])
        self.assertEqual(out.count("请输入 0 到 10 之间的整数"), 4)
        self.assertNotIn("账单编号（回车取消）", out)
        self.assertIn("账本为空", out)

    def test_cancel_add(self):
        out = self.run_menu(["2", "11", "", "1", "0"])
        self.assertIn("账本为空", out)
        self.assertNotIn("已新增账单", out)

    def test_query(self):
        out = self.run_menu(add + ["5", "1", "0", "11", "5", "1", "99", "0", "1"])
        self.assertIn("编号必须是正整数", out)
        self.assertIn("39.90", out)
        self.assertIn("C++ 习题册", out)
        self.assertIn("未找到账单", out)

    def test_keyword_multiple_matches(self):
        out = self.run_menu(lunch + add + dinner + ["5", "2", "食堂", "0", "1"])
        self.assertEqual(out.count("金额（元） |"), 1)
        self.assertLess(out.index("食堂午饭"), out.index("食堂晚饭"))
        self.assertNotIn("C++ 习题册", out)
        self.assertIn("共找到 2 笔账单", out)

    def test_keyword_item_only(self):
        out = self.run_menu(add + ["5", "2", "学习", "5", "2", "++ 习", "0", "1"])
        self.assertEqual(out.count("未找到账单"), 1)
        self.assertEqual(out.count("C++ 习题册"), 1)
        self.assertIn("共找到 1 笔账单", out)

    def test_keyword_empty_and_cancel(self):
        out = self.run_menu(["5", "2", "食堂"] + add +
                            ["5", "0", "5", "2", "", "5", "2", "   ", "1", "0", "1"])
        self.assertEqual(out.count("未找到账单"), 1)
        self.assertIn("不能全为空白", out)
        self.assertNotIn("共找到", out)
        self.assertEqual(out.count("C++ 习题册"), 1)

    def test_category_and_keyword(self):
        bills = lunch + add + dinner + breakfast
        for category in ["餐饮", "1"]:
            with self.subTest(category=category):
                out = self.run_menu(bills + ["5", "3", category, "0", "1"])
                self.assertIn("共找到 3 笔账单", out)
                self.assertLess(out.index("食堂午饭"), out.index("食堂晚饭"))
                self.assertLess(out.index("食堂晚饭"), out.index("早饭"))
                self.assertNotIn("C++ 习题册", out)
        out = self.run_menu(bills + ["5", "2", "食堂", "0", "1"])
        self.assertIn("共找到 2 笔账单", out)
        self.assertNotIn("早饭", out)

    def test_category_retry_and_cancel(self):
        out = self.run_menu(add + ["5", "3", "学", "6", "学习", "5", "3", "餐饮",
                                   "5", "3", "", "1", "0", "1"])
        self.assertEqual(out.count("请从上面的选项中选择"), 2)
        self.assertEqual(out.count("共找到 1 笔账单"), 1)
        self.assertEqual(out.count("未找到账单"), 1)
        self.assertEqual(out.count("C++ 习题册"), 2)

    def test_query_amount_inclusive(self):
        bills = lunch + add + dinner + breakfast
        out = self.run_menu(bills + ["5", "4", "18.50", "18.50", "0", "1"])
        self.assertIn("共找到 2 笔账单", out)
        self.assertLess(out.index("食堂午饭"), out.index("食堂晚饭"))
        self.assertNotIn("早饭", out)
        self.assertNotIn("C++ 习题册", out)

        out = self.run_menu(bills + ["5", "4", "8", "18.5", "0", "1"])
        self.assertIn("共找到 3 笔账单", out)
        self.assertIn("早饭", out)
        self.assertNotIn("C++ 习题册", out)

    def test_query_amount_invalid(self):
        out = self.run_menu(lunch + ["5", "4", "20.00", "18.50", "0", "1"])
        self.assertIn("最低金额不能大于最高金额", out)
        self.assertNotIn("食堂午饭", out)
        for bounds in [["-1"], ["0", "18.501"], ["100000000"], ["0", "abc"]]:
            with self.subTest(bounds=bounds):
                out = self.run_menu(lunch + ["5", "4"] + bounds + ["0", "1"])
                self.assertIn("金额格式有误", out)
                self.assertNotIn("共找到", out)

    def test_query_amount_no_match_and_cancel(self):
        out = self.run_menu(lunch + ["5", "4", "0", "18.49", "0", "1"])
        self.assertIn("未找到账单", out)
        self.assertNotIn("食堂午饭", out)
        for bounds in [[""], ["8", ""]]:
            with self.subTest(bounds=bounds):
                out = self.run_menu(lunch + ["5", "4"] + bounds + ["1", "0", "1"])
                self.assertNotIn("金额格式有误", out)
                self.assertNotIn("共找到", out)
                self.assertNotIn("未找到账单", out)
                self.assertEqual(out.count("食堂午饭"), 1)
        self.assertIn("账本仍有未保存的修改", self.run_menu(lunch + ["5", "4", "8"], status=1))

    def test_query_month(self):
        bills = lunch + breakfast + dinner
        out = self.run_menu(bills + ["5", "5", "2026-12", "0", "1"])
        self.assertLess(out.index("食堂午饭"), out.index("食堂晚饭"))
        self.assertNotIn("早饭", out)
        self.assertIn("共找到 2 笔账单", out)

        out = self.run_menu(bills + ["5", "5", "2027-01", "0", "1"])
        self.assertIn("早饭", out)
        self.assertNotIn("食堂", out)
        self.assertIn("共找到 1 笔账单", out)

        out = self.run_menu(bills + ["5", "5", "2026-01", "0", "1"])
        self.assertIn("未找到账单", out)
        self.assertNotIn("早饭", out)

    def test_query_month_invalid(self):
        november = ["2", "7", "2026-11-29", "学习", "打印讲义", "12.80", "校园卡"]
        for month in ["2026-1", "2026-00", "2026-13", "0000-01", "2026/12", "2026-12-07"]:
            with self.subTest(month=month):
                out = self.run_menu(november + lunch + ["5", "5", month, "0", "1"])
                self.assertIn("月份无效", out)
                self.assertNotIn("共找到", out)
                self.assertNotIn("未找到账单", out)
                self.assertNotIn("打印讲义", out)
                self.assertNotIn("食堂午饭", out)

    def test_query_month_empty_and_cancel(self):
        out = self.run_menu(["5", "5", "2027-01"] + lunch + ["5", "5", "", "1", "0", "1"])
        self.assertEqual(out.count("未找到账单"), 1)
        self.assertNotIn("月份无效", out)
        self.assertNotIn("共找到", out)
        self.assertEqual(out.count("食堂午饭"), 1)
        self.assertIn("账本仍有未保存的修改", self.run_menu(lunch + ["5", "5"], status=1))

    def test_sort_sample_all_orders(self):
        sample = Path(__file__).resolve().parents[1] / "data" / "data.txt"
        bills = []
        for row in sample.read_text(encoding="utf-8").splitlines():
            bills.extend(["2"] + row.split("\t"))
        cases = [
            ("1", "1", [1, 2, 3, 4, 5, 6, 7, 8, 9, 10]),
            ("1", "2", [10, 9, 8, 7, 6, 5, 4, 3, 2, 1]),
            ("2", "1", [7, 8, 2, 3, 1, 4, 5, 6, 10, 9]),
            ("2", "2", [9, 10, 6, 5, 1, 4, 3, 2, 8, 7]),
            ("3", "1", [8, 2, 6, 9, 7, 1, 4, 5, 3, 10]),
            ("3", "2", [3, 10, 5, 1, 4, 7, 9, 6, 2, 8]),
        ]
        for field, direction, expected in cases:
            with self.subTest(field=field, direction=direction):
                out = self.run_menu(bills + ["6", field, direction, "1", "0", "1"])
                self.assertEqual(bill_ids(out), expected + expected)

    def test_sort_amount_stable_and_append(self):
        # 先录入 4 号再录入同价的 1 号，让原尾节点 9 号排到最前。
        bills = add + dinner + lunch + breakfast
        subway = ["2", "2", "2026-12-01", "交通", "地铁通勤", "4.00", "微信"]
        out = self.run_menu(bills + ["6", "3", "1"] * 2 + subway + ["1", "0", "1"])
        expected = [9, 4, 1, 11]
        self.assertEqual(bill_ids(out), expected + expected + expected + [2])
        self.assertEqual(out.count("顺序未变"), 1)

    def test_sort_amount_empty_and_single(self):
        out = self.run_menu(["6", "3", "1"] + lunch + ["6", "3", "1", "0", "1"])
        self.assertIn("账本为空", out)
        self.assertIn("顺序未变", out)
        self.assertEqual(bill_ids(out), [1])

    def test_sort_switch_fields(self):
        # 先让 4 号排在 1 号前，再按日期和金额降序，同日、同价时保留这个顺序。
        bills = lunch + dinner + breakfast + add
        out = self.run_menu(bills + ["6", "1", "2", "6", "2", "2", "6", "3", "2", "0", "1"])
        self.assertEqual(bill_ids(out), [11, 9, 4, 1] + [9, 11, 4, 1] + [11, 4, 1, 9])

    def test_sort_cancel_and_retry(self):
        bills = dinner + breakfast + lunch
        out = self.run_menu(bills + ["6", "0", "6", "2", "0", "1",
                                     "6", "4", "1", "3", "1", "0", "1"])
        self.assertEqual(bill_ids(out), [4, 9, 1] + [1, 4, 9])
        self.assertIn("请输入 0 到 3 之间的整数", out)
        self.assertIn("请输入 0 到 2 之间的整数", out)

    def test_sort_end_of_input(self):
        for choices in [["6"], ["6", "2"]]:
            with self.subTest(choices=choices):
                out = self.run_menu(dinner + lunch + choices, status=1)
                self.assertIn("账本仍有未保存的修改", out)
                self.assertEqual(bill_ids(out), [])

    def test_edit_and_delete(self):
        out = self.run_menu(add + ["3", "11", "4", "12.301", "12.30",
                                   "1", "4", "11", "1", "1", "0", "1"])
        self.assertIn("最多两位小数", out)
        self.assertIn("已修改账单 11", out)
        self.assertIn("12.30", out)
        self.assertIn("已删除账单 11", out)
        self.assertIn("账本为空", out)

    def test_month(self):
        out = self.run_menu(add + ["7", "2", "2026-12", "0", "1"])
        self.assertIn("2026-12共 1 笔，支出合计 39.90 元", out)
        # 占比曾在 Windows 交叉编译版中全部显示为 0.00%，用样例固定检查。
        sample = Path(__file__).resolve().parents[1] / "data" / "data.txt"
        out = self.run_menu(["7", "2", "2026-12", "0"], start=sample)
        for text in ["学习  79.80 元  50.25%", "校园卡  37.00 元  23.30%", "现金  0.00 元  0.00%"]:
            self.assertIn(text, out)

    def test_budget_states(self):
        out = self.run_menu(add + [
            "8", "2026-12", "50.00",
            "8", "2026-12", "49.87",
            "8", "2026-12", "39.90",
            "8", "2026-12", "39.89",
            "0", "1",
        ])
        self.assertIn("预算正常", out)
        self.assertIn("剩余 10.10 元", out)
        self.assertIn("已使用超过 80% 的预算", out)
        self.assertIn("预算已用完，剩余 0.00 元", out)
        self.assertIn("已超支 0.01 元", out)

    def test_budget_invalid_and_cancel(self):
        out = self.run_menu(add + [
            "8", "2026-13",
            "8", "2026-12", "0",
            "8", "2026-12", "-10",
            "8", "",
            "8", "2026-12", "",
            "0", "1",
        ])
        self.assertIn("月份无效", out)
        self.assertEqual(out.count("预算须为大于 0 的金额"), 2)
        self.assertNotIn("已超支", out)

    def test_cancel_exit(self):
        out = self.run_menu(add + ["0", "0", "1", "0", "1"])
        self.assertEqual(out.count("账单尚未保存"), 2)
        self.assertIn("C++ 习题册", out)
        self.assertIn("已退出账单系统", out)

    def test_end_of_input(self):
        self.assertNotIn("账本仍有未保存的修改", self.run_menu([]))
        self.assertIn("账本仍有未保存的修改", self.run_menu(add + ["0"], status=1))


if __name__ == "__main__":
    unittest.main(verbosity=2)
