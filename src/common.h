#ifndef STUDENT_BILLS_COMMON_H
#define STUDENT_BILLS_COMMON_H

#include <string>
#include <vector>

using namespace std;

// 账单的六个业务字段按数据文件中的顺序排列。
struct Bill {
    int id;
    string date;
    string category;
    string item;
    double amount;
    string payType;
};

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

#endif
