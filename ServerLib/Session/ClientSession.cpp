#include "ClientSession.h"
#include "../Network/IOCPCore.h"

bool ClientSession::TryToClose() {
    bool expected = false;
    bool desired = true;

    {
        std::lock_guard<std::mutex> lock(io_lifecycle_mutex);
        if (!closing.compare_exchange_strong(expected, desired)) { // closing을 true로 바꿈
            return false;
        }

        CancelIoEx((HANDLE) sock, nullptr);
    }

    closesocket(sock);

    return true;
}


bool ClientSession::PostRecv(OVERLAPPEDEx& ex) {
    DWORD flag = 0;

    {
        std::lock_guard<std::mutex> lock(io_lifecycle_mutex);

        if (closing.load() == true) {
            return false;
        }

        ex.owner = shared_from_this();

        int res = WSARecv(sock, &ex.wsa_buf, 1, nullptr, &flag, &ex.overlapped, NULL);
        if (res == SOCKET_ERROR) {
            if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                ex.owner.reset();
                return false;
            }
        }
    }
    
    return true;
}

bool ClientSession::PostSend(OVERLAPPEDEx& ex) {
    DWORD flag = 0;

    {
        std::lock_guard<std::mutex> lock(io_lifecycle_mutex);
        if (closing.load() == true) {
            return false;
        }

        ex.owner = shared_from_this();

        int res = WSASend(sock, &ex.wsa_buf, 1, nullptr, flag, &ex.overlapped, NULL);
        if (res == SOCKET_ERROR) {
            if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                ex.owner.reset();
                return false;
            }
        }
        
    }
    return true;
}

std::shared_ptr<Packet> ClientSession::GeneratePacket(std::vector<std::byte> byte_array) const {

}
std::shared_ptr<ITask> ClientSession::HandlePacket(std::shared_ptr<Packet> packet) const {

}