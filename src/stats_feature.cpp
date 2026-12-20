#include "common.h"

#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>

using namespace std;

namespace {

// 判断一条账单是否属于指定月份。
// month 为空串表示统计全期，否则按日期前缀 "YYYY-MM" 精确比对。
bool monthMatches(const Bill& bill, const string& month) {
    return month.empty() || bill.date.compare(0, 7, month) == 0;
}

// 读取并校验一个 "YYYY-MM" 月份；用户回车或输入非法时返回 false。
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

// 向总额累加一笔（单位：分），溢出则提示并返回 false。
bool accumulate(long long& total, long long cents) {
    if (cents > numeric_limits<long long>::max() - total) {
        cout << "该时段的金额超出可统计范围。\n";
        return false;
    }
    total += cents;
    return true;
}

// 计算占比并格式化成两位小数的字符串，例如 "50.25%"。
string ratioText(long long part, long long whole) {
    ostringstream out;
    long double ratio = whole > 0 ? static_cast<long double>(part) * 100 / whole : 0.0L;
    out << fixed << setprecision(2) << ratio << '%';
    return out.str();
}

// 按固定的名称顺序打印一张分组清单；不在名单里的组补齐 0.00。
void printGroup(const string& title, const vector<string>& names,
                const map<string, long long>& amounts, long long total) {
    cout << title << '\n';
    for (const string& name : names) {
        long long cents = 0;
        map<string, long long>::const_iterator it = amounts.find(name);
        if (it != amounts.end()) {
            cents = it->second;
        }
        cout << "  " << name << "  " << moneyText(cents) << " 元  "
             << ratioText(cents, total) << '\n';
    }
}

}  // namespace

// ============================================================
// 菜单 7：支出统计
// 第一遍遍历累计总额、笔数、最高单笔，并同时做两类分组；
// 第二遍遍历再把所有"并列最高"的账单完整列出来。
// ============================================================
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
    map<string, long long> byCategory;
    map<string, long long> byPayType;

    // 第一遍：累计 + 分组（金额一律先转成"分"再运算）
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
        byCategory[node->bill.category] += cents;
        byPayType[node->bill.payType] += cents;
    }

    cout << (month.empty() ? "全期" : month)
         << "共 " << count << " 笔，支出合计 " << moneyText(total) << " 元。\n";
    if (count == 0) {
        cout << "该时段没有账单。\n";
        return;
    }

    // 平均每笔四舍五入到分：round(x) = (2x + n) / (2n) 的整数部分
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

    printGroup("各类别支出和占比", categories, byCategory, total);
    printGroup("各支付方式支出和占比", payTypes, byPayType, total);
}

// ============================================================
// 菜单 8：月度预算
// 关键点：80% 阈值用整数分比较（spent*5 与 budget*4），
// 不拿四舍五入后的百分比判断，避免一分钱之差被吞掉。
// ============================================================
void budgetMenu(const Ledger& ledger) {
    cout << "\n月预算检查\n";
    string month;
    if (!askMonth(month)) {
        return;
    }
    string input;
    if (!readLine("该月预算（元，回车返回）：", input) || input.empty()) {
        return;
    }
    long long budget = 0;
    if (!parseMoney(input, budget) || budget <= 0) {
        cout << "预算须为大于 0 的金额，最多保留两位小数。\n";
        return;
    }

    // 累加该月总支出（分）
    long long spent = 0;
    for (const Node* node = ledger.head; node; node = node->next) {
        if (monthMatches(node->bill, month) && !accumulate(spent, toCents(node->bill.amount))) {
            return;
        }
    }

    // 使用率显示两位小数；若舍入后恰好是 80%/100%，但真实值有偏差，就注明略高/略低
    string usage = ratioText(spent, budget);
    if (usage == "100.00%" && spent != budget) {
        usage = spent < budget ? "略低于 100%" : "略高于 100%";
    } else if (usage == "80.00%" && spent * 5 != budget * 4) {
        usage = spent * 5 < budget * 4 ? "略低于 80%" : "略高于 80%";
    }

    cout << month << " 预算 " << moneyText(budget) << " 元，已支出 "
         << moneyText(spent) << " 元，使用率 " << usage << "。\n";

    if (spent > budget) {
        cout << "已超支 " << moneyText(spent - budget) << " 元。\n";
    } else if (spent == budget) {
        cout << "预算已用完，剩余 0.00 元。\n";
    } else if (spent * 5 > budget * 4) {  // 使用率严格超过 80%
        cout << "预算预警：已使用超过 80% 的预算。\n";
        cout << "剩余 " << moneyText(budget - spent) << " 元。\n";
    } else {
        cout << "预算正常。\n";
        cout << "剩余 " << moneyText(budget - spent) << " 元。\n";
    }
}