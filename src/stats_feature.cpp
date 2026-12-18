#include "common.h"

#include <iostream>
#include <limits>

using namespace std;

namespace {

bool monthMatches(const Bill& bill, const string& month) {
    return month.empty() || bill.date.compare(0, 7, month) == 0;
}

bool askMonth(string& month) {
    if (!readLine("请输入月份（YYYY-MM，回车返回）：", month) || month.empty()) {
        return false;
    }
    if (!validMonth(month)) {
        cout << "月份无效，请按 YYYY-MM 输入。\n";
        return false;
    }
    return true;
}

bool accumulate(long long& total, long long cents) {
    if (cents > numeric_limits<long long>::max() - total) {
        cout << "该时段的金额超出可统计范围。\n";
        return false;
    }
    total += cents;
    return true;
}

}  // namespace

void statsMenu(const Ledger& ledger) {
    cout << "\n支出统计\n1. 全部账单  2. 指定月份  0. 返回\n";
    int mode = 0;
    if (!readChoice("请选择：", 0, 2, mode) || mode == 0) {
        return;
    }

    string month;
    if (mode == 2 && !askMonth(month)) {
        return;
    }

    long long total = 0;
    long long count = 0;
    long long highest = 0;
    for (const Node* node = ledger.head; node; node = node->next) {
        if (!monthMatches(node->bill, month)) {
            continue;
        }
        long long cents = toCents(node->bill.amount);
        if (!accumulate(total, cents)) {
            return;
        }
        ++count;
        if (cents > highest) {
            highest = cents;
        }
    }

    cout << (month.empty() ? "全期" : month)
         << "共 " << count << " 笔，支出合计 " << moneyText(total) << " 元。\n";
    if (count == 0) {
        cout << "该时段没有账单。\n";
        return;
    }

    // 平均每笔四舍五入到分
    long long average = (total * 2 + count) / (2 * count);
    cout << "平均每笔 " << moneyText(average) << " 元。\n"
         << "最高单笔 " << moneyText(highest) << " 元，对应账单：\n";

    // 第二遍：并列最高的账单全部列出
    printBillHeader();
    for (const Node* node = ledger.head; node; node = node->next) {
        if (monthMatches(node->bill, month) && toCents(node->bill.amount) == highest) {
            printBill(node->bill);
        }
    }
}