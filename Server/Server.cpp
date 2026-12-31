// Server.cpp : 서버의 실행부입니다. 구현부 아님. 단순 Server 객체를 사용해 실행만 합니다.

#include <iostream>
#include <winsock2.h>
#include <windows.h>
#include <memory>
#include <thread>

#include "Server/Server.h"

int main() {
    Server server;
    server.ServerRun();

    return 0;
}