#ifdef _WIN32
#define NOMINMAX
#define _WIN32_WINNT 0x0601
#include <winsock2.h>
#include <windows.h>
#include <wincrypt.h>
#include <shellapi.h>
#include <commdlg.h>
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstdlib>
#include <chrono>
#include <sys/wait.h>
typedef int SOCKET;
const int INVALID_SOCKET = -1;
void closesocket(SOCKET fd) { close(fd); }
unsigned long GetTickCount() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
#endif
#include <iostream>
#include <sstream>
#include <cstdio>
#include <algorithm>
#include "panel.h"

// 本机窗口只通过带随机路径的回环地址连接。
namespace {
// 只选择路径，不在对话框中读写。保存和覆盖确认统一由账本流程处理。
string choosePath(bool save) {
#ifdef _WIN32
    wchar_t file[MAX_PATH] = {};
    OPENFILENAMEW dialog = {};
    dialog.lStructSize = sizeof dialog;
    dialog.lpstrFile = file;
    dialog.nMaxFile = MAX_PATH;
    dialog.lpstrFilter = L"账本 (*.txt, *.tsv)\0*.txt;*.tsv\0所有文件\0*.*\0";
    dialog.lpstrDefExt = save ? L"txt" : nullptr;
    dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
                   OFN_HIDEREADONLY | (save ? OFN_NOTESTFILECREATE : OFN_FILEMUSTEXIST);
    if (save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog)) {
        char path[4 * MAX_PATH];
        if (WideCharToMultiByte(CP_UTF8,0,file,-1,path,sizeof path,nullptr,nullptr))
            return path;
    }
#else
    (void)save;
#endif
    return "";
}

string token() {
    unsigned char bytes[20];
#ifdef _WIN32
    HCRYPTPROV provider=0;
    if(!CryptAcquireContextA(&provider,NULL,NULL,PROV_RSA_FULL,CRYPT_VERIFYCONTEXT)) return "";
    BOOL ok=CryptGenRandom(provider,sizeof(bytes),bytes);
    CryptReleaseContext(provider,0);
    if(!ok) return "";
#else
    arc4random_buf(bytes, sizeof(bytes));
#endif
    string result,hex="0123456789abcdef";
    for(unsigned char b:bytes) { result+=hex[b/16]; result+=hex[b%16]; }
    return result;
}
void reply(SOCKET c,string type,const string& body,int code=200) {
    ostringstream msg;
    msg << "HTTP/1.1 " << code << (code==200?" OK":" Error") << "\r\nContent-Type: "
        << type << "; charset=utf-8\r\nConnection: close\r\nCache-Control: no-store\r\n"
        << "X-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\n"
        << "Content-Security-Policy: default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; img-src data:; connect-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'\r\n"
        << "Content-Length: " << body.size() << "\r\n\r\n" << body;
    string out=msg.str();
    for(size_t sent=0;sent<out.size();) {
        int n=send(c,out.data()+sent,int(out.size()-sent),0);
        if(n<=0) return;
        sent+=n;
    }
}
bool handle(SOCKET c,Panel& p,const string& host,const string& base) {
    string req;
    char buf[4096];
    const auto start = GetTickCount();
#ifdef _WIN32
    DWORD timeout=1200;
#else
    timeval timeout={1,200000};
    int on=1;
    setsockopt(c,SOL_SOCKET,SO_NOSIGPIPE,&on,sizeof(on));
#endif
    setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,(char*)&timeout,sizeof(timeout));
    setsockopt(c,SOL_SOCKET,SO_SNDTIMEO,(char*)&timeout,sizeof(timeout));
    while(req.find("\r\n\r\n")==string::npos) {
        int n=recv(c,buf,sizeof(buf),0);
        if(n<=0 || req.size()+n>24576 || GetTickCount()-start>3500) return true;
        req.append(buf,n);
    }
    size_t end=req.find("\r\n\r\n")+4;
    string head=req.substr(0,end);
    istringstream input(head);
    string method,url,version,line;
    input >> method >> url >> version;
    getline(input,line);
    map<string,string> headers;
    while(getline(input,line) && line!="\r") {
        size_t mark=line.find(':');
        if(mark==string::npos) return true;
        string key=line.substr(0,mark);
        for(char& ch:key) ch=char(tolower((unsigned char)ch));
        if(headers.count(key)) return true;
        string val=line.substr(mark+1);
        if(!val.empty() && val.back()=='\r') val.pop_back();
        headers[key]=val.substr(std::min(val.size(),val.find_first_not_of(" \t")));
    }
    if(headers["host"]!=host || url.compare(0,base.size(),base)!=0 || headers.count("transfer-encoding")) {
        reply(c,"text/plain","Not found",404); return true;
    }
    string path=url.substr(base.size());
    if(method=="GET" && path.empty()) {reply(c,"text/html",p.page(true)); return true;}
    if(method=="GET" && path.size()==14 && path.substr(0,7)=="report/" && validMonth(path.substr(7))) {
        reply(c,"text/html",p.page(false,path.substr(7))); return true;
    }
    if(method!="POST" || path!="action" || headers["origin"]!="http://"+host || headers["x-mf01"]!="1") {
        reply(c,"text/plain","Forbidden",403); return true;
    }
    int len=0;
    if(!parseId(headers["content-length"],len) || len>4096) {reply(c,"text/plain","请求过长",400);return true;}
    while(req.size()<end+len) {
        int n=recv(c,buf,sizeof(buf),0);
        if(n<=0 || GetTickCount()-start>3500) return true;
        req.append(buf,n);
    }
    string body=req.substr(end,len);
    if (body=="pick-open" || body=="pick-save") {
        reply(c,"text/plain",choosePath(body=="pick-save"));
        return true;
    }
    // 过期窗口不能结束另一个窗口正在编辑的账本。
    const string quit = to_string(p.revision) + "\tquit\t";
    if (body==quit+"discard" || (body==quit+"clean" && !p.book.dirty)) {
        reply(c,"text/plain","OK");return false;
    }
    string result;
    string error=p.command(body, &result);
    if(error.empty()) reply(c,"application/json",result.empty()?p.data():result);
    else reply(c,"text/plain",error,400);
    return true;
}
void windowFor(const string& url) {
#ifdef _WIN32
    // 优先打开独立窗口。其他安装路径直接使用用户设置的默认浏览器。
    const char* browsers[]={
        "C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe",
        "C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe"
    };
    string args="--app="+url+" --window-size=1280,720";
    for(const char* browser:browsers) {
        if(GetFileAttributesA(browser)!=INVALID_FILE_ATTRIBUTES &&
           (INT_PTR)ShellExecuteA(NULL,"open",browser,args.c_str(),NULL,SW_SHOWNORMAL)>32) return;
    }
    ShellExecuteA(NULL,"open",url.c_str(),NULL,NULL,SW_SHOWNORMAL);
#else
    const pid_t pid = fork();
    if (pid == 0) {
        execl("/usr/bin/open", "open", url.c_str(), (char*)nullptr);
        _exit(1);
    }
    if (pid > 0) waitpid(pid, nullptr, 0);
#endif
}
int serve(Panel& p,bool launch) {
    string secret=token();
    if(secret.empty()) return 2;
    SOCKET server=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(server==INVALID_SOCKET) return 3;
    sockaddr_in addr={};
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
#ifdef _WIN32
    int size=sizeof(addr);
#else
    socklen_t size=sizeof(addr);
#endif
    if(::bind(server,(sockaddr*)&addr,size)!=0 || listen(server,8)!=0 ||
       getsockname(server,(sockaddr*)&addr,&size)!=0) {closesocket(server);return 4;}
    ostringstream host;
    host << "127.0.0.1:" << ntohs(addr.sin_port);
    string base="/"+secret+"/",url="http://"+host.str()+base;
    cout << url << endl << "MF-01  账本服务运行中。请保留此窗口，用图形界面 0 键保存并退出。\n";
    if(launch) windowFor(url);
    bool running=true;
    while(running) {
        SOCKET client=accept(server,NULL,NULL);
        if(client==INVALID_SOCKET) break;
        running=handle(client,p,host.str(),base);
        closesocket(client);
    }
    closesocket(server);
    return 0;
}
}
int main(int argc,char** argv) {
#ifdef _WIN32
    UINT in=GetConsoleCP(),out=GetConsoleOutputCP();
    if(in) SetConsoleCP(CP_UTF8);
    if(out) SetConsoleOutputCP(CP_UTF8);
#endif
    Panel panel;
    int result=0;
    string mode=argc>1?argv[1]:"";
    if(mode=="--terminal") result=runMenu();
    else if(mode=="--preview") {panel.startBook(true);cout << panel.page(false);}
    else {
#ifdef _WIN32
        WSADATA w;
        if(WSAStartup(MAKEWORD(2,2),&w)!=0) result=1;
        else { result=serve(panel,mode!="--test"); WSACleanup(); }
#else
        result=serve(panel,mode!="--test");
#endif
    }
    cout.flush();
#ifdef _WIN32
    if(in) SetConsoleCP(in);
    if(out) SetConsoleOutputCP(out);
#endif
    return result;
}
