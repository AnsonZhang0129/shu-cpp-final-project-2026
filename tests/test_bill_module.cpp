#include "common.h"

#include <iostream>
#include <sstream>
#include <string>

using namespace std;

namespace {

struct TestRunner {
    int passed = 0;
    int failed = 0;

    void check(bool condition, const string& name) {
        if (condition) {
            ++passed;
            cout << "[PASS] " << name << '\n';
        } else {
            ++failed;
            cout << "[FAIL] " << name << '\n';
        }
    }
};

Bill makeBill(int id, double amount = 18.50) {
    return Bill{id, "2026-12-18", "餐饮", "食堂午饭", amount, "校园卡"};
}

void testValidation(TestRunner& test) {
    int id = 0;
    test.check(parseId("7", id) && id == 7, "parse positive id");
    test.check(parseId("2147483647", id), "parse largest int id");
    test.check(!parseId("0", id), "reject zero id");
    test.check(!parseId("-1", id), "reject negative id");
    test.check(!parseId("12a", id), "reject id with trailing text");
    test.check(!parseId("2147483648", id), "reject overflowing id");

    long long cents = 0;
    test.check(parseMoney("0.01", cents) && cents == 1, "parse minimum amount");
    test.check(parseMoney("18.5", cents) && cents == 1850, "parse one decimal");
    test.check(parseMoney("99999999.99", cents) && cents == 9999999999LL,
               "parse maximum amount");
    test.check(!parseMoney("100000000", cents), "reject amount over limit");
    test.check(!parseMoney("1.005", cents), "reject three decimals");
    test.check(!parseMoney("1.", cents), "reject missing decimals");
    test.check(!parseMoney(".5", cents), "reject missing integer part");
    test.check(moneyText(1) == "0.01", "format cents");
    test.check(moneyText(-5) == "-0.05", "format negative cents");

    test.check(validDate("2024-02-29"), "accept leap day");
    test.check(!validDate("2025-02-29"), "reject non-leap day");
    test.check(!validDate("2026-04-31"), "reject invalid month day");
    test.check(!validDate("2026-1-1"), "reject non-padded date");
    test.check(validMonth("2026-12"), "accept valid month");
    test.check(!validMonth("2026-13"), "reject invalid month");

    test.check(validItem("食堂午饭"), "accept Chinese description");
    test.check(validItem("C++ 习题册"), "accept description with spaces");
    test.check(validItem("书\u3000包"), "accept embedded wide space");
    test.check(!validItem("\u3000"), "reject blank wide space");
    test.check(!validItem("中\u2028间"), "reject line separator");
    test.check(!validItem("坏\t字"), "reject control character");

    string error;
    Bill bill = makeBill(7);
    test.check(validBill(bill, error), "accept valid bill");
    bill.amount = 1.234;
    test.check(!validBill(bill, error), "reject bill with three decimals");
    bill = makeBill(7);
    bill.payType = "银行卡";
    test.check(!validBill(bill, error), "reject unknown pay type");
    test.check(categories.size() == 5 && payTypes.size() == 5
                   && toCents(18.50) == 1850,
               "check option lists and cent conversion");
}

void testCrud(TestRunner& test) {
    Ledger ledger;
    string error;

    test.check(addBill(ledger, makeBill(1), error), "add first bill");
    test.check(addBill(ledger, makeBill(2, 4.00), error), "append second bill");
    test.check(addBill(ledger, makeBill(3, 39.90), error), "append third bill");
    test.check(findBill(ledger, 2) && findBill(ledger, 2)->amount == 4.00,
               "find existing bill");
    test.check(!findBill(ledger, 99), "find missing bill");
    test.check(!addBill(ledger, makeBill(2), error) && error == "编号已存在",
               "reject duplicate id");

    Bill invalid = makeBill(4);
    invalid.date = "2025-02-29";
    test.check(!addBill(ledger, invalid, error), "reject invalid new bill");

    Bill replacement = makeBill(2, 25.50);
    replacement.item = "晚饭";
    test.check(updateBill(ledger, 2, replacement, error),
               "update whole bill");
    test.check(findBill(ledger, 2)->item == "晚饭"
                   && findBill(ledger, 2)->amount == 25.50,
               "read updated fields");

    Bill changedId = makeBill(9);
    test.check(!updateBill(ledger, 2, changedId, error)
                   && error == "账单编号不能修改",
               "reject id change");

    Bill badAmount = makeBill(2, 1.234);
    test.check(!updateBill(ledger, 2, badAmount, error),
               "reject invalid update");
    test.check(findBill(ledger, 2)->amount == 25.50,
               "invalid update keeps original");

    test.check(!updateBill(ledger, 99, makeBill(99), error)
                   && error == "未找到账单",
               "reject update for missing id");

    test.check(removeBill(ledger, 1) && ledger.head->bill.id == 2
                   && !findBill(ledger, 1),
               "remove head");
    test.check(removeBill(ledger, 3) && ledger.tail->bill.id == 2
                   && ledger.tail->next == nullptr,
               "remove tail");
    test.check(addBill(ledger, makeBill(4), error) && ledger.tail->bill.id == 4,
               "append after removing tail");
    test.check(removeBill(ledger, 2) && ledger.head->bill.id == 4
                   && ledger.head == ledger.tail,
               "remove head from two-node ledger");

    Ledger middleLedger;
    addBill(middleLedger, makeBill(1), error);
    addBill(middleLedger, makeBill(2), error);
    addBill(middleLedger, makeBill(3), error);
    test.check(removeBill(middleLedger, 2)
                   && middleLedger.head->bill.id == 1
                   && middleLedger.tail->bill.id == 3
                   && middleLedger.head->next == middleLedger.tail
                   && middleLedger.tail->next == nullptr
                   && !findBill(middleLedger, 2),
               "remove middle from three-node ledger");
    test.check(removeBill(ledger, 4) && ledger.head == nullptr
                   && ledger.tail == nullptr,
               "remove only node");
    test.check(addBill(ledger, makeBill(5), error) && ledger.head->bill.id == 5
                   && ledger.tail->bill.id == 5,
               "reuse empty ledger");
    test.check(!removeBill(ledger, 99), "reject removing missing id");
}

void testMenus(TestRunner& test) {
    istringstream input("7\n2026-12-18\n2\n地铁\n4.50\n1\n");
    streambuf* oldInput = cin.rdbuf(input.rdbuf());
    ostringstream output;
    streambuf* oldOutput = cout.rdbuf(output.rdbuf());

    Ledger ledger;
    test.check(addMenu(ledger), "add bill through menu");
    const Bill* added = findBill(ledger, 7);
    test.check(added && added->category == "交通" && added->item == "地铁"
                   && added->amount == 4.50 && added->payType == "微信",
               "menu stores all fields");

    istringstream editInput("7\n4\n8.50\n");
    cin.clear();
    cin.rdbuf(editInput.rdbuf());
    test.check(editMenu(ledger) && findBill(ledger, 7)->amount == 8.50,
               "edit amount through menu");

    istringstream badEditInput("7\n4\n1.234\n\n");
    cin.clear();
    cin.rdbuf(badEditInput.rdbuf());
    test.check(!editMenu(ledger) && findBill(ledger, 7)->amount == 8.50,
               "invalid menu edit keeps original");

    istringstream deleteInput("7\n1\n");
    cin.clear();
    cin.rdbuf(deleteInput.rdbuf());
    test.check(deleteMenu(ledger) && ledger.head == nullptr && ledger.tail == nullptr,
               "delete through menu");

    cin.rdbuf(oldInput);
    cout.rdbuf(oldOutput);
}

}  // namespace

int main() {
    TestRunner test;
    testValidation(test);
    testCrud(test);
    testMenus(test);
    cout << "Passed: " << test.passed << ", Failed: " << test.failed << '\n';
    return test.failed == 0 ? 0 : 1;
}
