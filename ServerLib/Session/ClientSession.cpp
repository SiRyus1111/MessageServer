#include "ClientSession.h"
#include "../Network/IOCPCore.h"

bool ClientSession::TryToClose() {
    bool expected = false;
    bool desired = true;

    {
        std::unique_lock<std::mutex> lock(io_lifecycle_mutex);
        if (!closing.compare_exchange_strong(expected, desired)) { // closing을 true로 바꿈
            return false;
        }

        CancelIoEx((HANDLE) sock, nullptr);

        io_lifecycle_cv.wait(lock, [&] () { return remain_io == 0; });
    }

    delete send_overlapped_ex;
    delete recv_overlapped_ex;

    closesocket(sock);

    return true;
}

// remain_io--는 다른 곳에서 함.
bool ClientSession::FinishIoIfClosingLocked() {

    if (closing.load() == true) {
        if (--remain_io == 0) {
            io_lifecycle_cv.notify_all();
        }
        return true;
    }

    return false;
}

bool ClientSession::PostRecv(OVERLAPPEDEx*& ex) {
    DWORD flag = 0;

    {
        std::lock_guard<std::mutex> lock(io_lifecycle_mutex);
        if (FinishIoIfClosingLocked() == true) {
            return false;
        }

        int res = WSARecv(sock, &ex->wsa_buf, 1, nullptr, &flag, &ex->overlapped, NULL);
        if (res == SOCKET_ERROR) {
            if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                --remain_io;
                // TODO : 여기 notify_all() 해야하나?
                return false;
            }
        }
    }
    
    return true;
}

bool ClientSession::PostSend(OVERLAPPEDEx*& ex) {
    DWORD flag = 0;

    {
        std::lock_guard<std::mutex> lock(io_lifecycle_mutex);
        if (FinishIoIfClosingLocked() == true) {
            return false;
        }

        int res = WSASend(sock, &ex->wsa_buf, 1, nullptr, flag, &ex->overlapped, NULL);
        if (res == SOCKET_ERROR) {
            if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                --remain_io;
                // TODO : 여기 notify_all() 해야하나?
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