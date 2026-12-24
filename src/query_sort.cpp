#include "common.h"

#include <iostream>

using namespace std;

namespace {

enum QueryMode { ById = 1, ByKeyword, ByCategory, ByAmount, ByMonth };

// 编号唯一，找到一笔就可以返回。
void queryById(const Ledger& ledger) {
    string text;
    while (readLine("查询编号（回车返回）：", text) && !text.empty()) {
        int id;
        if (!parseId(text, id)) {
            cout << "编号必须是正整数。\n";
            continue;
        }
        const Bill* bill = findBill(ledger, id);
        if (bill) {
            printBillHeader();
            printBill(*bill);
        } else {
            cout << "未找到账单。\n";
        }
        return;
    }
}

// 查询下限可以是 0，金额格式和精度沿用记账时的解析规则。
bool readAmountBound(const string& prompt, long long& cents) {
    string input;
    if (!readLine(prompt, input) || input.empty()) return false;
    if (!parseMoney(input, cents)) {
        cout << "金额格式有误，请输入 0 至 99999999.99 元，最多两位小数。\n";
        return false;
    }
    return true;
}

// 先读取查询条件，再按原顺序显示所有命中的账单。
void queryByCondition(const Ledger& ledger, int mode) {
    string text;
    long long lower = 0, upper = 0;
    if (mode == ByCategory) {
        if (!readCategory(text)) return;
    } else if (mode == ByAmount) {
        if (!readAmountBound("最低金额（元，含，回车返回）：", lower) ||
            !readAmountBound("最高金额（元，含，回车返回）：", upper)) {
            return;
        }
        if (lower > upper) {
            cout << "最低金额不能大于最高金额。\n";
            return;
        }
    } else if (mode == ByMonth) {
        if (!readLine("查询月份（YYYY-MM，回车返回）：", text) || text.empty()) {
            return;
        }
        // “2026-1”同时是 11 月和 12 月的前缀，必须先校验完整年月。
        if (!validMonth(text)) {
            cout << "月份无效，请按 YYYY-MM 输入。\n";
            return;
        }
    } else {
        if (!readLine("消费说明关键词（回车返回）：", text) || text.empty()) {
            return;
        }
        if (!validItem(text)) {
            cout << "请输入有效的关键词，不能全为空白。\n";
            return;
        }
    }

    size_t count = 0;
    for (const Node* p = ledger.head; p != nullptr; p = p->next) {
        bool matches;
        if (mode == ByCategory) {
            matches = (p->bill.category == text);
        } else if (mode == ByAmount) {
            // 两个端点和账单都用整数分比较，允许上下限相等。
            const long long cents = toCents(p->bill.amount);
            matches = (lower <= cents && cents <= upper);
        } else if (mode == ByMonth) {
            matches = (p->bill.date.substr(0, 7) == text);
        } else {
            matches = (p->bill.item.find(text) != string::npos);
        }
        if (matches) {
            if (count == 0) printBillHeader();
            printBill(p->bill);
            ++count;
        }
    }
    if (count == 0) {
        cout << "未找到账单。\n";
    } else {
        cout << "共找到 " << count << " 笔账单。\n";
    }
}

}  // namespace

void queryMenu(const Ledger& ledger) {
    int mode;
    if (!readChoice("查询方式：1 编号、2 说明关键词、3 类别、4 金额区间、5 月份、0 返回：",
                    0, ByMonth, mode)
        || mode == 0) {
        return;
    }
    if (mode == ById) {
        queryById(ledger);
    } else {
        queryByCondition(ledger, mode);
    }
}

bool sortByAmount(Ledger& ledger) {
    if (!ledger.head) return false;

    // 从首节点到 sortedTail 已经有序，逐次处理它后面的一笔。
    Node dummy = {};
    dummy.next = ledger.head;
    Node* sortedTail = ledger.head;
    bool changed = false;
    while (sortedTail->next) {
        Node* current = sortedTail->next;
        const long long cents = toCents(current->bill.amount);
        if (toCents(sortedTail->bill.amount) <= cents) {
            sortedTail = current;
            continue;
        }

        // 摘下当前节点，跳过前面所有同价账单，再插到第一笔更贵的账单前。
        sortedTail->next = current->next;
        Node* previous = &dummy;
        while (previous->next && toCents(previous->next->bill.amount) <= cents) {
            previous = previous->next;
        }
        current->next = previous->next;
        previous->next = current;
        changed = true;
    }
    ledger.head = dummy.next;
    ledger.tail = sortedTail;
    return changed;
}
