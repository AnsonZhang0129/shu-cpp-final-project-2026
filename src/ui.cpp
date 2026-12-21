#include "common.h"

#include <iomanip>
#include <iostream>
#include <sstream>

using namespace std;

bool readLine(const string& prompt, string& text) {
    cout << prompt << flush;
    if (!getline(cin, text)) {
        return false;
    }
    if (!text.empty() && text.back() == '\r') {
        text.pop_back();
    }
    return true;
}

bool readChoice(const string& prompt, int low, int high, int& value) {
    string text;
    while (readLine(prompt, text)) {
        istringstream input(text);
        int selected;
        char extra;
        if ((input >> selected) && !(input >> extra) && selected >= low && selected <= high) {
            value = selected;
            return true;
        }
        cout << "请输入 " << low << " 到 " << high << " 之间的整数。\n";
    }
    return false;
}

void printBillHeader() {
    cout << "      编号 | 日期       | 类别 |  金额（元） | 支付方式 | 消费说明\n";
}

void printBill(const Bill& bill) {
    // 固定说明列之前的字段宽度，避免中文内容挤乱表格。
    const bool threeCharacters = bill.payType == "支付宝" || bill.payType == "校园卡";
    cout << setw(10) << bill.id << " | " << bill.date << " | " << bill.category
         << " | " << setw(11) << moneyText(toCents(bill.amount)) << " | "
         << bill.payType << (threeCharacters ? "  " : "    ") << " | " << bill.item << '\n';
}

void listBills(const Ledger& ledger) {
    if (!ledger.head) {
        cout << "账本为空。\n";
        return;
    }
    printBillHeader();
    for (const Node* node = ledger.head; node; node = node->next) {
        printBill(node->bill);
    }
}

namespace {

bool readBillId(int& id) {
    string text;
    while (readLine("账单编号（回车取消）：", text) && !text.empty()) {
        if (parseId(text, id)) {
            return true;
        }
        cout << "编号必须是正整数。\n";
    }
    return false;
}

bool readOption(const string& label, const vector<string>& options,
                string& selected) {
    for (size_t i = 0; i < options.size(); ++i) {
        cout << i + 1 << ' ' << options[i] << "  ";
    }
    cout << '\n';
    string text;
    while (readLine(label + "（输入序号或名称）：", text) && !text.empty()) {
        int index;
        if (parseId(text, index) && static_cast<size_t>(index) <= options.size()) {
            selected = options[index - 1];
            return true;
        }
        for (const string& option : options) {
            if (text == option) {
                selected = option;
                return true;
            }
        }
        cout << "请从上面的选项中选择。\n";
    }
    return false;
}

bool readField(int field, Bill& bill) {
    string text;
    switch (field) {
        case 1:
            while (readLine("日期（YYYY-MM-DD）：", text) && !text.empty()) {
                if (validDate(text)) {
                    bill.date = text;
                    return true;
                }
                cout << "请输入有效日期，例如 2026-12-07。\n";
            }
            break;
        case 2:
            return readCategory(bill.category);
        case 3:
            while (readLine("消费说明：", text) && !text.empty()) {
                if (validItem(text)) {
                    bill.item = text;
                    return true;
                }
                cout << "说明不能全为空格，请输入有效的 UTF-8 单行文本。\n";
            }
            break;
        case 4: {
            long long cents;
            while (readLine("金额（元）：", text) && !text.empty()) {
                if (parseMoney(text, cents) && cents > 0) {
                    bill.amount = cents / 100.0;
                    return true;
                }
                cout << "金额范围为 0.01 至 99999999.99 元，最多两位小数。\n";
            }
            break;
        }
        case 5:
            return readOption("支付方式", payTypes, bill.payType);
    }
    return false;
}

const Bill* chooseBill(const Ledger& ledger) {
    if (!ledger.head) {
        cout << "账本为空。\n";
        return nullptr;
    }
    int id;
    while (readBillId(id)) {
        const Bill* bill = findBill(ledger, id);
        if (bill) {
            printBillHeader();
            printBill(*bill);
            return bill;
        }
        cout << "未找到该编号，请重新输入或回车取消。\n";
    }
    return nullptr;
}

}  // namespace

// 录入和查询使用同一份类别清单，都接受序号和名称。
bool readCategory(string& category) {
    return readOption("消费类别", categories, category);
}

bool addMenu(Ledger& ledger) {
    cout << "新增账单，任一字段回车可取消。\n";
    Bill bill = {};
    do {
        if (!readBillId(bill.id)) return false;
        if (!findBill(ledger, bill.id)) break;
        cout << "编号已存在，请换一个编号。\n";
    } while (true);
    for (int field = 1; field <= 5; ++field) {
        if (!readField(field, bill)) return false;
    }
    string error;
    if (!addBill(ledger, bill, error)) {
        cout << "新增失败：" << error << '\n';
        return false;
    }
    cout << "已新增账单 " << bill.id << "。\n";
    return true;
}

bool editMenu(Ledger& ledger) {
    const Bill* original = chooseBill(ledger);
    if (!original) return false;
    int field;
    if (!readChoice("修改哪一项？1 日期、2 类别、3 消费说明、4 金额、5 支付方式、0 取消：",
                    0, 5, field) || field == 0) {
        return false;
    }
    Bill replacement = *original;
    if (!readField(field, replacement)) return false;
    if (replacement.date == original->date && replacement.category == original->category &&
        replacement.item == original->item && replacement.amount == original->amount &&
        replacement.payType == original->payType) {
        cout << "输入的值与原记录相同。\n";
        return false;
    }
    string error;
    if (!updateBill(ledger, original->id, replacement, error)) {
        cout << "修改失败：" << error << '\n';
        return false;
    }
    cout << "已修改账单 " << replacement.id << "。\n";
    return true;
}

bool deleteMenu(Ledger& ledger) {
    const Bill* bill = chooseBill(ledger);
    if (!bill) return false;
    const int id = bill->id;
    int confirm;
    if (!readChoice("删除这条账单？1 确认、0 取消：", 0, 1, confirm) || confirm == 0) {
        return false;
    }
    if (!removeBill(ledger, id)) return false;
    cout << "已删除账单 " << id << "。\n";
    return true;
}
