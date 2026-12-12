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
