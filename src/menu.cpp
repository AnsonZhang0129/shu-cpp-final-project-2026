#include "book_session.h"

#include <iostream>
#include <sstream>

using namespace std;

namespace {
void showMenu(const BookSession& book) {
    cout << "\n============================================\n"
         << "  MARGIN  /  大学生账单管理系统\n"
         << "  " << (book.path.empty() ? "新账本" : book.path)
         << (book.dirty ? "  [未保存]" : "") << "\n"
         << "--------------------------------------------\n"
         << "  1. 浏览账单        2. 新增账单\n"
         << "  3. 修改账单        4. 删除账单\n"
         << "  5. 查询账单        6. 排序账单\n"
         << "  7. 消费统计        8. 月度预算\n"
         << "  9. 保存账单       10. 重新打开账本\n"
         << "  L. 单链表查找      0. 退出\n"
         << "============================================\n";
}

// 只有写盘成功才更新路径和未保存标志。另存到已有文件时先征得确认。
bool saveMenu(BookSession& book, const Ledger& ledger) {
    string path, error;
    if (!readLine(book.path.empty() ? "保存路径（回车取消）：" :
                  "回车保存到当前文件，输入新路径另存，输入 0 取消：", path)) return false;
    if (path == "0") return false;
    if (path.empty()) path = book.path;
    if (path.empty()) return false;
    bool confirm = false;
    if (!book.save(path, ledger, false, confirm, error) && confirm) {
        int choice;
        if (!readChoice("文件已存在。1 确认覆盖，0 取消：", 0, 1, choice) || !choice) return false;
        book.save(path, ledger, true, confirm, error);
    }
    if (!error.empty()) {
        cout << "保存失败，" << error << '\n';
        return false;
    }
    cout << "保存成功，" << book.path << '\n';
    return true;
}

// 允许放弃仅表示可以尝试下一步。加载失败时旧账本仍然有效。
bool canLeave(BookSession& book, const Ledger& ledger) {
    if (!book.dirty) return true;
    int choice;
    if (!readChoice("账单尚未保存。1 放弃修改，2 先保存，0 返回：", 0, 2, choice))
        return false;
    if (choice == 2) return saveMenu(book, ledger);
    return choice == 1;
}

bool openMenu(BookSession& book, Ledger& ledger, bool startup) {
    string path, error;
    if (!readLine(startup ? "输入已有账本路径，直接回车新建空账本：" :
                  "打开账本路径（回车取消）：" , path)) return false;
    if (path.empty()) return startup;
    if (!canLeave(book, ledger)) return false;
    if (!book.open(path, ledger, error)) {
        cout << "打开失败，" << error << "。原账本保持不变。\n";
        return false;
    }
    cout << "打开成功，" << book.path << '\n';
    return true;
}

void traceMenu(const Ledger& ledger) {
    int id;
    string text;
    if (!readLine("查找编号：", text) || text.empty()) return;
    if (!parseId(text, id)) {
        cout << "请输入正整数编号。\n";
        return;
    }
    int step = 0;
    cout << "从 head 开始，按 next 向后查找\n";
    for (const Node* p = ledger.head; p; p = p->next) {
        cout << "  " << ++step << "  #" << p->bill.id << "  " << p->bill.date;
        if (p->bill.id == id) {
            cout << "  找到 " << p->bill.item << '\n';
            return;
        }
        if (p->next) cout << "  -> #" << p->next->bill.id << '\n';
        else cout << "  -> nullptr\n";
    }
    cout << "到达 nullptr，未找到 #" << id << "。\n";
}
} // namespace

// 两个可执行程序的终端入口共用同一套流程。
int runMenu() {
    Ledger ledger;
    BookSession book;
    cout << "MARGIN MF-01  /  选择账本\n";
    while (cin && !openMenu(book, ledger, true)) {
        if (cin) cout << "请重新选择文件，或回车新建。\n";
    }
    while (cin) {
        showMenu(book);
        string line;
        int choice;
        char extra;
        if (!readLine("请输入选项（0 到 10 或 L）：", line)) break;
        if (line == "l" || line == "L") {
            traceMenu(ledger);
            continue;
        }
        istringstream input(line);
        if (!(input >> choice) || (input >> extra) || choice < 0 || choice > 10) {
            cout << "请输入 0 到 10 之间的整数或 L。\n";
            continue;
        }
        bool changed = false;
        switch (choice) {
            case 1: listBills(ledger); break;
            case 2: changed = addMenu(ledger); break;
            case 3: changed = editMenu(ledger); break;
            case 4: changed = deleteMenu(ledger); break;
            case 5: queryMenu(ledger); break;
            case 6: changed = sortMenu(ledger); break;
            case 7: statsMenu(ledger); break;
            case 8: budgetMenu(ledger); break;
            case 9: saveMenu(book, ledger); break;
            case 10: openMenu(book, ledger, false); break;
            case 0:
                if (!canLeave(book, ledger)) break;
                cout << "已退出账单系统。\n";
                return 0;
        }
        if (changed) book.dirty = true;
    }
    if (book.dirty) {
        cout << "\n输入已结束，账本仍有未保存的修改。\n";
        return 1;
    }
    return 0;
}
