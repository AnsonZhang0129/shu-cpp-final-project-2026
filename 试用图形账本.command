#!/bin/bash
# 在 macOS 上编译并打开本机演示。与 Windows 构建读取同一份界面和 C++ 源码。
set -eu
cd "$(dirname "$0")"
root="$PWD"
mkdir -p "$root/build/mf01"
build="$root/build/mf01"
cd prototypes/MF-01
src=../../src
printf '正在编译图形账本…\n' >&2
# 把长页面分块嵌入，避免单个 C++ 字符串字面量过长。
LC_ALL=C awk '
BEGIN { printf "const string screenHtml = string(R\"MF01(" }
{ if (n+length($0)>30000) { printf ")MF01\") + string(R\"MF01("; n=0 }
  print; n+=length($0)+1 }
END { print ")MF01\");" }' screen.html > "$build/screen.inc"
c++ -std=c++11 -Wall -Wextra -Wpedantic -I "$src" -I "$build" \
  panel.cpp local.cpp "$src"/{menu,book_session,storage,ledger,crud,validation,ui,query_sort,stats_feature}.cpp \
  -o "$build/MF-01"
exec "$build/MF-01" "$@"
