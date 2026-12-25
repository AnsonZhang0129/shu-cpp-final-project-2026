#ifndef STUDENT_BILLS_COMMON_H
#define STUDENT_BILLS_COMMON_H

#include <map>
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

// 账本拥有全部节点。禁用浅拷贝，否则两个账本会指向同一批节点，
// 析构时重复释放；需要替换整本账时用 swapWith 交换指针。
struct Ledger {
    Node* head;   // 首节点，空账本时为 nullptr
    Node* tail;   // 尾节点，追加时直接接在它后面
    Ledger();                      // 构造空账本
    ~Ledger();                     // 释放所有节点
    Ledger(const Ledger&) = delete;
    Ledger& operator=(const Ledger&) = delete;
    void append(const Bill& bill);  // 尾部追加一条账单
    void swapWith(Ledger& other);   // 交换两个账本的链表
};

// 账单增删改与排序接口
const Bill* findBill(const Ledger& ledger, int id);
bool addBill(Ledger& ledger, const Bill& bill, string& error);
bool updateBill(Ledger& ledger, int id,
                const Bill& replacement, string& error);
bool removeBill(Ledger& ledger, int id);

// 查询仅返回当前账本里记录的只读指针，增删改后须重新查询。
enum QueryMode { ById = 1, ByKeyword, ByCategory, ByAmount, ByMonth, ByPayment };
bool queryBills(const Ledger& ledger, QueryMode mode, const string& value,
                const string& upper, vector<const Bill*>& rows, string& error,
                bool quickSearch = false);

// 金额按分累计。终端和图形页都从同一份统计结果取数。
struct SpendingStats {
    long long count = 0, total = 0, highest = 0;
    map<string, long long> byCategory, byPayType;
    vector<const Bill*> highestBills;
    bool add(const Bill& bill);
    long long average() const;
};
bool summarize(const Ledger& ledger, const string& month, SpendingStats& result);
string ratioText(long long part, long long whole);

enum class BudgetState { Unset, Normal, Warning, UsedUp, Over };
struct BudgetResult {
    BudgetState state;
    long long remaining;
    string usage;
};
BudgetResult evaluateBudget(long long spent, long long limit);

// 排序只调整节点连接，顺序改变时返回 true。
enum class SortField { Id = 1, Date, Amount };
bool sortBills(Ledger& ledger, SortField field, bool ascending);
bool sortByAmount(Ledger& ledger);  // MF-01 原型使用的金额升序入口

// 类别与支付方式清单
extern const vector<string> categories;
extern const vector<string> payTypes;

// 字段解析与校验接口
bool parseId(const string& text, int& value);
bool parseMoney(const string& text, long long& cents);
long long toCents(double amount);
string moneyText(long long cents);
bool validItem(const string& item);
bool validDate(const string& date);
bool validMonth(const string& month);
bool validBill(const Bill& bill, string& error);

// 账本文件读写接口：读取失败时保留原账本内容
bool pathExists(const string& path, bool& exists);
bool loadLedger(const string& path, Ledger& ledger, string& error);
bool saveLedger(const string& path, const Ledger& ledger, string& error);

// 终端输入输出与菜单接口
bool readLine(const string& prompt, string& text);
bool readChoice(const string& prompt, int low, int high, int& value);
bool readCategory(string& category);
void printBillHeader();
void printBill(const Bill& bill);
void listBills(const Ledger& ledger);
bool addMenu(Ledger& ledger);
bool editMenu(Ledger& ledger);
bool deleteMenu(Ledger& ledger);
void queryMenu(const Ledger& ledger);
bool sortMenu(Ledger& ledger);
void statsMenu(const Ledger& ledger);
void budgetMenu(const Ledger& ledger);

#endif
