#pragma once
#include "book_session.h"
#include <map>

// 这里只保存界面状态。真正的账单始终交给小组已有的 Ledger 管理。
struct Panel {
    Ledger ledger;
    BookSession book;
    bool ready = false, demo = false;
    map<string,long long> budget;
    int revision;
    string date;
    string animation;
    Panel();
    string page(bool live, const string& onlyMonth="") const;
    string data(const string& onlyMonth="") const;
    string command(const string& input, string* result = nullptr);
    void startBook(bool sample);
};
