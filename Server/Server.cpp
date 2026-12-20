// Server.cpp : 서버의 실행부입니다. 구현부 아님. 단순 Server 객체를 사용해 실행만 합니다.

#include <iostream>
#include <winsock2.h>
#include <windows.h>
#include <memory>
#include <thread>

#include "Packet/Packet.h"

const uint32_t BUFFER_SIZE = 1024;
const uint32_t RECV_MODE = 3;
const uint32_t SEND_MODE = 5;
const uint16_t SERVER_PORT = 9000;

HANDLE ComPort = INVALID_HANDLE_VALUE;

enum class IO_State {
    HEADER_RECV,
    PAYLOAD_RECV,
    PACKET_SEND
};

struct IO_DATA {
    OVERLAPPED overlapped;
    WSABUF wsa_buf;
    char buffer[BUFFER_SIZE];
    IO_State state;
};

struct SOCK_DATA {
    SOCKET sock;
    sockaddr_in addr;
};

void Close(IO_DATA* io_data, SOCK_DATA* sock_data) {
    closesocket(sock_data->sock);
    delete io_data;
    delete sock_data;
}

void IOThread() {
    DWORD bytes;
    SOCK_DATA* key;
    OVERLAPPED* overlapped{};
    DWORD flag = 0;
    while (true) {
        overlapped = nullptr;
        BOOL CP_pop_res = GetQueuedCompletionStatus(ComPort, &bytes, (unsigned long long*) &key, &overlapped, INFINITE);

        SOCKET sock = key->sock;
        IO_DATA* io_data = reinterpret_cast<IO_DATA*>(overlapped);

        if (CP_pop_res == FALSE) {
            Close(io_data, key);
            continue;
        }

        if (io_data->state == IO_State::HEADER_RECV) {
            if (bytes < io_data->wsa_buf.len) {
                if (bytes == 0) {
                    // 상대 연결 종료 예외 처리
                    Close(io_data, key);
                    continue;
                }
                io_data->wsa_buf.len -= bytes;
                io_data->wsa_buf.buf += bytes;
                io_data->overlapped = OVERLAPPED{};
                if (WSARecv(sock, &io_data->wsa_buf, 1, nullptr, &flag, &io_data->overlapped, NULL) == SOCKET_ERROR) {
                    if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                        Close(io_data, key);
                    }
                }

            }
            else {
                PacketHeader* header = reinterpret_cast<PacketHeader*>(io_data->buffer);
                io_data->state = IO_State::PAYLOAD_RECV;
                io_data->wsa_buf.len = header->GetLength();
                if (io_data->wsa_buf.len > BUFFER_SIZE - sizeof(PacketHeader)) {
                    Close(io_data, key);
                    continue;
                }
                if (io_data->wsa_buf.len == 0) {
                    io_data->state = IO_State::PACKET_SEND;
                    io_data->wsa_buf.len = sizeof(PacketHeader);
                    io_data->wsa_buf.buf = io_data->buffer;
                    io_data->overlapped = OVERLAPPED{};
                    if (WSASend(sock, &io_data->wsa_buf, 1, nullptr, flag, &io_data->overlapped, NULL) == SOCKET_ERROR) {
                        if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                            Close(io_data, key);
                        }
                    }
                    continue;
                }
                io_data->wsa_buf.buf = io_data->buffer + sizeof(PacketHeader);
                io_data->overlapped = OVERLAPPED{};
                if (WSARecv(sock, &io_data->wsa_buf, 1, nullptr, &flag, &io_data->overlapped, NULL) == SOCKET_ERROR) {
                    if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                        Close(io_data, key);
                    }
                }
            }
            continue;
        }
        else if (io_data->state == IO_State::PAYLOAD_RECV) {
            if (bytes < io_data->wsa_buf.len) {
                if (bytes == 0) {
                    // 상대 연결 종료 예외 처리
                    Close(io_data, key);
                    continue;
                }
                io_data->wsa_buf.len -= bytes;
                io_data->wsa_buf.buf += bytes;
                io_data->overlapped = OVERLAPPED{};
                if (WSARecv(sock, &io_data->wsa_buf, 1, nullptr, &flag, &io_data->overlapped, NULL) == SOCKET_ERROR) {
                    if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                        Close(io_data, key);
                    }
                }
            }
            else {
                PacketHeader* header = reinterpret_cast<PacketHeader*>(io_data->buffer);
                io_data->state = IO_State::PACKET_SEND;
                io_data->wsa_buf.len = sizeof(PacketHeader) + header->GetLength();
                io_data->wsa_buf.buf = io_data->buffer;
                io_data->overlapped = OVERLAPPED{};
                if (WSASend(sock, &io_data->wsa_buf, 1, nullptr, flag, &io_data->overlapped, NULL) == SOCKET_ERROR) {
                    if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                        Close(io_data, key);
                    }
                }
            }
            continue;
        }
        else if (io_data->state == IO_State::PACKET_SEND) {
            if (bytes < io_data->wsa_buf.len) {
                io_data->wsa_buf.len -= bytes;
                io_data->wsa_buf.buf += bytes;
                io_data->overlapped = OVERLAPPED{};
                if (WSASend(sock, &io_data->wsa_buf, 1, nullptr, flag, &io_data->overlapped, NULL) == SOCKET_ERROR) {
                    if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                        Close(io_data, key);
                    }
                }
            }
            else {
                io_data->state = IO_State::HEADER_RECV;
                io_data->wsa_buf.len = sizeof(PacketHeader);
                io_data->wsa_buf.buf = io_data->buffer;
                io_data->overlapped = OVERLAPPED{};
                if (WSARecv(sock, &io_data->wsa_buf, 1, nullptr, &flag, &io_data->overlapped, NULL) == SOCKET_ERROR) {
                    if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                        Close(io_data, key);
                    }
                }
            }
            continue;
        }
    }
}

int main()
{
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::cout << "WSAStartup() Failed. Errcode : " << WSAGetLastError() << '\n';
        return 1;
    }

    ComPort = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 1);
    if (ComPort == NULL) {
        std::cout << "CreateIoCompletionPort() Failed. Errcode : " << WSAGetLastError() << '\n';
    }

    std::thread IoThread(IOThread);
    IoThread.detach();

    SOCKET serv_sock = WSASocket(AF_INET, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);
    u_long mode = 1;
    if (ioctlsocket(serv_sock, FIONBIO, &mode) == SOCKET_ERROR) {
        std::cout << "ioctlsocket() Failed. Errcode : " << WSAGetLastError() << '\n';
        return 1;
    }

    sockaddr_in serv_addr{};
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(SERVER_PORT);
    serv_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(serv_sock, (sockaddr*)&serv_addr, sizeof(serv_addr))) {
        std::cout << "bind() Failed. Errcode : " << WSAGetLastError() << '\n';
    }

    if (listen(serv_sock, SOMAXCONN)) {
        std::cout << "listend() Failed. Errcode : " << WSAGetLastError() << '\n';
    }

    while (true) {
        sockaddr_in client_addr{};
        int addr_len = sizeof(client_addr);
        SOCKET client_sock;
        while (true) {
            client_sock = accept(serv_sock, (sockaddr*)&client_addr, &addr_len);
            if (client_sock == INVALID_SOCKET) {
                if (int error_code = WSAGetLastError(); error_code == WSAEWOULDBLOCK) {
                    Sleep(1);
                    continue;
                }
                else {
                    std::cout << "accept() Failed. Errcode : " << error_code << '\n';
                    return 1;
                }
            }
            else {
                break;
            }
        }

        SOCK_DATA* key = new SOCK_DATA;
        key->addr = client_addr;
        key->sock = client_sock;

        CreateIoCompletionPort((HANDLE) client_sock, ComPort, (unsigned long long) key, 0);
        // 예외 처리 하기 귀찮아서 빼먹음

        IO_DATA* data = new IO_DATA;
        data->overlapped = OVERLAPPED{};
        data->state = IO_State::HEADER_RECV;
        data->wsa_buf.buf = data->buffer;
        data->wsa_buf.len = sizeof(PacketHeader);
        DWORD recv_bytes;
        int flags = 0;

        if (WSARecv(client_sock, &data->wsa_buf, 1, &recv_bytes, (DWORD*)&flags, &data->overlapped, NULL) == SOCKET_ERROR) {
            Close(data, key);
        }
        
    }

    return 0;
}