#include "common.h"

#include <iostream>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

// 每次操作结束后重新显示菜单。
void showMenu() {
    cout << "\n============================\n"
         << "     大学生账单管理系统\n"
         << "============================\n"
         << " 1. 浏览账单\n"
         << " 2. 新增账单\n"
         << " 3. 修改账单\n"
         << " 4. 删除账单\n"
         << " 5. 按编号查询\n"
         << " 6. 排序（待接入）\n"
         << " 7. 消费统计\n"
         << " 8. 月度预算（待接入）\n"
         << " 9. 保存账单（待接入）\n"
         << "10. 重新打开账本（待接入）\n"
         << " 0. 退出\n"
         << "============================\n";
}

// 只查找和显示记录，不改变账本。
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

int runMenu() {
    Ledger ledger;
    cout << "当前使用临时账本，退出后不会保存数据。\n";
    while (cin) {
        showMenu();
        int choice;
        if (!readChoice("请输入选项（0 到 10）：", 0, 10, choice)) {
            break;
        }
        switch (choice) {
            case 1: listBills(ledger); break;
            case 2: addMenu(ledger); break;
            case 3: editMenu(ledger); break;
            case 4: deleteMenu(ledger); break;
            case 5: queryById(ledger); break;
            case 7: statsMenu(ledger); break;
            case 0: {
                // 暂未接入文件保存，账本非空时防止误退出。
                if (ledger.head) {
                    int confirm;
                    if (!readChoice("账单尚未保存。1 放弃并退出，0 返回：", 0, 1, confirm)
                        || confirm == 0) {
                        break;
                    }
                }
                cout << "已退出账单系统。\n";
                return 0;
            }
            default:
                cout << "该功能暂未接入，请选择其他选项。\n";
        }
    }
    if (ledger.head) {
        cout << "\n输入已结束，临时账本未保存。\n";
        return 1;
    }
    return 0;
}

int main() {
#ifdef _WIN32
    // 双击启动时控制台可能使用 GBK，菜单和账单内容使用 UTF-8。
    const UINT inputCP = GetConsoleCP();
    const UINT outputCP = GetConsoleOutputCP();
    DWORD mode;
    const bool changeInput = inputCP && inputCP != CP_UTF8 &&
        GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode);
    const bool changeOutput = outputCP && outputCP != CP_UTF8 &&
        GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode);
    if (changeInput) SetConsoleCP(CP_UTF8);
    if (changeOutput) SetConsoleOutputCP(CP_UTF8);
#endif

    int result = runMenu();

#ifdef _WIN32
    // 先输出最后一条提示，再恢复原终端的编码。
    cout.flush();
    if (changeOutput) SetConsoleOutputCP(outputCP);
    if (changeInput) SetConsoleCP(inputCP);
#endif
    return result;
}
