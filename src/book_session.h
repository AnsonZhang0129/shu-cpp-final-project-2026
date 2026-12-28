#pragma once
#include "common.h"

// 路径用 UTF-8 展示。dirty 表示自上次成功加载或保存后，账单或顺序是否改过。
struct BookSession {
    string path;
    bool dirty = false;
    bool open(const string& name, Ledger& ledger, string& error, int maxRows = 0);
    bool save(const string& name, const Ledger& ledger, bool overwrite,
              bool& needsConfirm, string& error);
};

int runMenu();
