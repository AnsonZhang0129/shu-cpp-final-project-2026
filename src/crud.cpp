#include "common.h"

using namespace std;

bool validBill(const Bill& bill, string& error);

namespace {

Node* nodeById(Node* head, int id) {
    for (Node* node = head; node; node = node->next) {
        if (node->bill.id == id) {
            return node;
        }
    }
    return nullptr;
}

}  // namespace

const Bill* findBill(const Ledger& ledger, int id) {
    const Node* node = nodeById(ledger.head, id);
    return node ? &node->bill : nullptr;
}

bool addBill(Ledger& ledger, const Bill& bill, string& error) {
    if (!validBill(bill, error)) {
        return false;
    }
    if (findBill(ledger, bill.id)) {
        error = "编号已存在";
        return false;
    }

    ledger.append(bill);
    error.clear();
    return true;
}

bool updateBill(Ledger& ledger, int id, const Bill& replacement, string& error) {
    if (id != replacement.id) {
        error = "账单编号不能修改";
        return false;
    }
    if (!validBill(replacement, error)) {
        return false;
    }
    Node* node = nodeById(ledger.head, id);
    if (!node) {
        error = "未找到账单";
        return false;
    }

    node->bill = replacement;
    error.clear();
    return true;
}

bool removeBill(Ledger& ledger, int id) {
    Node* previous = nullptr;
    Node* current = ledger.head;
    while (current && current->bill.id != id) {
        previous = current;
        current = current->next;
    }
    if (!current) {
        return false;
    }

    if (previous) {
        previous->next = current->next;
    } else {
        ledger.head = current->next;
    }
    if (current == ledger.tail) {
        ledger.tail = previous;
    }
    delete current;
    return true;
}
