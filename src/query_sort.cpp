#include "common.h"

#include <iostream>

using namespace std;

namespace {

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

// 类别要完全相同，消费说明只要包含关键词即可。
void queryByText(const Ledger& ledger, bool byCategory) {
    string text;
    if (byCategory) {
        if (!readCategory(text)) return;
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
        if (byCategory) {
            matches = (p->bill.category == text);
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
    if (!readChoice("查询方式：1 编号、2 说明关键词、3 类别、0 返回：", 0, 3, mode)
        || mode == 0) {
        return;
    }
    if (mode == 1) {
        queryById(ledger);
    } else {
        queryByText(ledger, mode == 3);
    }
}
