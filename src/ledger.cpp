#include "common.h"

#include <utility>

using namespace std;

Ledger::Ledger() : head(nullptr), tail(nullptr) {}

Ledger::~Ledger() {
    while (head) {
        Node* next = head->next;
        delete head;
        head = next;
    }
}

void Ledger::append(const Bill& bill) {
    Node* node = new Node{bill, nullptr};
    if (tail) {
        tail->next = node;
    } else {
        head = node;
    }
    tail = node;
}

void Ledger::swapWith(Ledger& other) {
    swap(head, other.head);
    swap(tail, other.tail);
}
