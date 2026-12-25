#include "common.h"

#include <algorithm>
#include <cctype>
#include <iostream>

using namespace std;

// 原来的图形搜索框也能用小写字母找英文说明。
static string lowerText(string text) {
    for (char& c : text) c = tolower(static_cast<unsigned char>(c));
    return text;
}

// 每种条件只校验一次。范围查询的两个端点都以整数分参与比较。
bool queryBills(const Ledger& ledger, QueryMode mode, const string& value,
                const string& upper, vector<const Bill*>& rows, string& error,
                bool quickSearch) {
    rows.clear();
    error.clear();
    long long low = 0, high = 0;
    if (mode == ById) {
        int id;
        if (!parseId(value, id)) {
            error = "编号必须是正整数。";
            return false;
        }
        const Bill* bill = findBill(ledger, id);
        if (bill) rows.push_back(bill);
        return true;
    }
    if (mode == ByCategory) {
        if (find(categories.begin(), categories.end(), value) == categories.end())
            error = "请选择有效的消费类别。";
    } else if (mode == ByPayment) {
        // 图形账本保留原先按支付方式筛选的功能。
        if (find(payTypes.begin(), payTypes.end(), value) == payTypes.end())
            error = "请选择有效的支付方式。";
    } else if (mode == ByMonth) {
        // 2026-1 也能匹配 11 月和 12 月的前缀，必须先校验完整年月。
        if (!validMonth(value)) error = "月份无效，请按 YYYY-MM 输入。";
    } else if (mode == ByAmount) {
        if (!parseMoney(value, low) || !parseMoney(upper, high))
            error = "金额格式有误，请输入 0 至 99999999.99 元，最多两位小数。";
        else if (low > high) error = "最低金额不能大于最高金额。";
    } else if (mode == ByKeyword) {
        if (!validItem(value)) error = "请输入有效的关键词，不能全为空白。";
    } else {
        error = "查询方式无效。";
    }
    if (!error.empty()) return false;

    const string keyword = quickSearch ? lowerText(value) : value;
    for (const Node* p = ledger.head; p; p = p->next) {
        const Bill& b = p->bill;
        bool matches;
        if (mode == ByCategory) {
            matches = b.category == value;
        } else if (mode == ByAmount) {
            const long long cents = toCents(b.amount);
            matches = low <= cents && cents <= high;
        } else if (mode == ByPayment) {
            matches = b.payType == value;
        } else if (mode == ByMonth) {
            matches = b.date.substr(0, 7) == value;
        } else {
            const string& item = quickSearch ? lowerText(b.item) : b.item;
            matches = item.find(keyword) != string::npos;
            if (quickSearch) {
                // 同一个输入框也接受类别、支付方式和日期的部分文字。
                matches = matches || b.category.find(value) != string::npos ||
                    b.payType.find(value) != string::npos || b.date.find(value) != string::npos;
            }
        }
        if (matches) rows.push_back(&b);
    }
    return true;
}

namespace {

// 降序时交换比较双方。字段相等时两个方向都返回 false，保留原有顺序。
bool comesBefore(const Bill& left, const Bill& right, SortField field, bool ascending) {
    const Bill& a = ascending ? left : right;
    const Bill& b = ascending ? right : left;
    if (field == SortField::Id) return a.id < b.id;
    // 日期已校验为固定宽度的 YYYY-MM-DD，按字符串比较即可。
    if (field == SortField::Date) return a.date < b.date;
    return toCents(a.amount) < toCents(b.amount);
}

}  // namespace

// 终端只处理交互。图形页可以直接传入条件，无需模拟键盘输入。
void queryMenu(const Ledger& ledger) {
    int mode;
    if (!readChoice("查询方式：1 编号、2 说明关键词、3 类别、4 金额区间、5 月份、0 返回：",
                    0, ByMonth, mode) || mode == 0) return;
    string value, upper, error;
    vector<const Bill*> rows;
    do {
        if (mode == ByCategory) {
            if (!readCategory(value)) return;
        } else if (mode == ByAmount) {
            if (!readLine("最低金额（元，含，回车返回）：", value) || value.empty()) return;
            long long cents;
            // 下限不合法时立即提示，不再读取上限。
            if (parseMoney(value, cents) &&
                (!readLine("最高金额（元，含，回车返回）：", upper) || upper.empty())) return;
        } else {
            const char* prompt = mode == ById ? "查询编号（回车返回）：" :
                mode == ByMonth ? "查询月份（YYYY-MM，回车返回）：" : "消费说明关键词（回车返回）：";
            if (!readLine(prompt, value) || value.empty()) return;
        }
        if (queryBills(ledger, static_cast<QueryMode>(mode), value, upper, rows, error)) break;
        cout << error << '\n';
        if (mode != ById) return;
    } while (true);

    if (rows.empty()) {
        cout << "未找到账单。\n";
        return;
    }
    printBillHeader();
    for (const Bill* bill : rows) printBill(*bill);
    if (mode != ById) cout << "共找到 " << rows.size() << " 笔账单。\n";
}

bool sortBills(Ledger& ledger, SortField field, bool ascending) {
    if (!ledger.head) return false;

    // 从首节点到 sortedTail 已经有序，逐次处理它后面的一笔。
    Node dummy = {};
    dummy.next = ledger.head;
    Node* sortedTail = ledger.head;
    bool changed = false;
    while (sortedTail->next) {
        Node* current = sortedTail->next;
        if (!comesBefore(current->bill, sortedTail->bill, field, ascending)) {
            sortedTail = current;
            continue;
        }

        // 摘下当前节点，跳过相等项，插在第一笔应排在它后面的账单前。
        sortedTail->next = current->next;
        Node* previous = &dummy;
        while (previous->next &&
               !comesBefore(current->bill, previous->next->bill, field, ascending)) {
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

bool sortByAmount(Ledger& ledger) {
    return sortBills(ledger, SortField::Amount, true);
}

bool sortMenu(Ledger& ledger) {
    int field, direction;
    if (!readChoice("排序字段：1 编号、2 日期、3 金额、0 返回：", 0, 3, field)
        || field == 0) {
        return false;
    }
    if (!readChoice("排序方向：1 升序、2 降序、0 返回：", 0, 2, direction)
        || direction == 0) {
        return false;
    }
    if (!ledger.head) {
        cout << "账本为空，无需排序。\n";
        return false;
    }

    const bool ascending = direction == 1;
    const bool changed = sortBills(ledger, static_cast<SortField>(field), ascending);
    const char* names[] = {"", "编号", "日期", "金额"};
    cout << "已按" << names[field] << (ascending ? "升序" : "降序")
         << (changed ? "排列。\n" : "排列，顺序未变。\n");
    listBills(ledger);
    return changed;
}
