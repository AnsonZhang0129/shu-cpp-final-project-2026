#ifndef STUDENT_BILLS_COMMON_H
#define STUDENT_BILLS_COMMON_H

#include <string>
#include <vector>

using namespace std;

// 账单系统的公共头文件。各模块的实现文件只依赖这里的声明，
// 修改接口时请同步检查 crud.cpp、ui.cpp、validation.cpp 等调用方。

// 账单的六个业务字段按数据文件中的顺序排列。
struct Bill {
    int id;           // 账单编号，全账本唯一
    string date;      // 消费日期，格式 YYYY-MM-DD
    string category;  // 消费类别
    string item;      // 消费说明
    double amount;    // 金额（元）
    string payType;   // 支付方式
};

// 单链表节点：保存一条账单和指向下一节点的指针。
struct Node {
    Bill bill;
    Node* next;
};

// 账本拥有全部节点。禁用浅拷贝，读取文件成功后用 swapWith 替换整本账。
struct Ledger {
    Node* head;
    Node* tail;
    Ledger();
    ~Ledger();
    Ledger(const Ledger&) = delete;
    Ledger& operator=(const Ledger&) = delete;
    void append(const Bill& bill);
    void swapWith(Ledger& other);
};

// 账单增删改接口
const Bill* findBill(const Ledger& ledger, int id);
bool addBill(Ledger& ledger, const Bill& bill, string& error);
bool updateBill(Ledger& ledger, int id,
                const Bill& replacement, string& error);
bool removeBill(Ledger& ledger, int id);

// 字段校验与菜单接口
extern const vector<string> categories;
extern const vector<string> payTypes;
bool parseId(const string& text, int& value);
bool parseMoney(const string& text, long long& cents);
long long toCents(double amount);
string moneyText(long long cents);
bool validItem(const string& item);
bool validDate(const string& date);
bool validMonth(const string& month);
bool validBill(const Bill& bill, string& error);

bool readLine(const string& prompt, string& text);
bool readChoice(const string& prompt, int low, int high, int& value);
void printBillHeader();
void printBill(const Bill& bill);
void listBills(const Ledger& ledger);
bool addMenu(Ledger& ledger);
bool editMenu(Ledger& ledger);
bool deleteMenu(Ledger& ledger);
void statsMenu(const Ledger& ledger);
void budgetMenu(const Ledger& ledger);

#endif
