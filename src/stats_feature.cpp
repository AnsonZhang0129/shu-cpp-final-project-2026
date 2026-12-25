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

// 计算占比并格式化成两位小数的字符串，例如 "50.25%"。
string ratioText(long long part, long long whole) {
    ostringstream out;
    long double ratio = whole > 0 ? static_cast<long double>(part) * 100 / whole : 0.0L;
    out << fixed << setprecision(2) << ratio << '%';
    return out.str();
}

// 终端与图形页逐笔调用。并列最高的账单保留原来的相对顺序。
bool SpendingStats::add(const Bill& bill) {
    const long long cents = toCents(bill.amount);
    if (cents > numeric_limits<long long>::max() - total) return false;
    total += cents;
    ++count;
    byCategory[bill.category] += cents;
    byPayType[bill.payType] += cents;
    if (cents > highest) {
        highest = cents;
        highestBills.clear();
    }
    if (cents == highest) highestBills.push_back(&bill);
    return true;
}

long long SpendingStats::average() const {
    if (count == 0) return 0;
    // 用余数四舍五入到分，避免将总金额乘二。
    return total / count + (total % count >= (count + 1) / 2);
}

bool summarize(const Ledger& ledger, const string& month, SpendingStats& result) {
    result = SpendingStats();
    for (const Node* p = ledger.head; p; p = p->next) {
        if (monthMatches(p->bill, month) && !result.add(p->bill)) return false;
    }
    return true;
}

// 先用分判断状态，再计算显示文字。预算上限由 parseMoney 限定。
BudgetResult evaluateBudget(long long spent, long long limit) {
    if (limit <= 0) return {BudgetState::Unset, 0, "未设置"};
    BudgetState state = BudgetState::Normal;
    if (spent > limit) state = BudgetState::Over;
    else if (spent == limit) state = BudgetState::UsedUp;
    else if (spent * 5 > limit * 4) state = BudgetState::Warning;

    string usage = ratioText(spent, limit);
    if (usage == "100.00%" && spent != limit) {
        usage = spent < limit ? "略低于 100%" : "略高于 100%";
    } else if (usage == "80.00%" && spent * 5 != limit * 4) {
        usage = spent * 5 < limit * 4 ? "略低于 80%" : "略高于 80%";
    }
    return {state, limit - spent, usage};
}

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

    SpendingStats stats;
    if (!summarize(ledger, month, stats)) {
        cout << "该时段的金额超出可统计范围。\n";
        return;
    }
    cout << (month.empty() ? "全期" : month) << "共 " << stats.count
         << " 笔，支出合计 " << moneyText(stats.total) << " 元。\n";
    if (!stats.count) {
        cout << "该时段没有账单。\n";
        return;
    }
    cout << "平均每笔 " << moneyText(stats.average()) << " 元。\n"
         << "最高单笔 " << moneyText(stats.highest) << " 元，对应账单：\n";
    printBillHeader();
    for (const Bill* bill : stats.highestBills) printBill(*bill);
    printGroup("各类别支出和占比", categories, stats.byCategory, stats.total);
    printGroup("各支付方式支出和占比", payTypes, stats.byPayType, stats.total);
}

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

    SpendingStats stats;
    if (!summarize(ledger, month, stats)) {
        cout << "该时段的金额超出可统计范围。\n";
        return;
    }
    const BudgetResult result = evaluateBudget(stats.total, budget);
    cout << month << " 预算 " << moneyText(budget) << " 元，已支出 "
         << moneyText(stats.total) << " 元，使用率 " << result.usage << "。\n";
    if (result.state == BudgetState::Over) {
        cout << "已超支 " << moneyText(-result.remaining) << " 元。\n";
    } else if (result.state == BudgetState::UsedUp) {
        cout << "预算已用完，剩余 0.00 元。\n";
    } else {
        cout << (result.state == BudgetState::Warning ?
                 "预算预警：已使用超过 80% 的预算。\n" : "预算正常。\n");
        cout << "剩余 " << moneyText(result.remaining) << " 元。\n";
    }
}
