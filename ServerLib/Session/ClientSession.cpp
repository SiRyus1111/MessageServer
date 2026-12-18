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

        io_lifecycle_cv.wait(lock, [&] () { return io_pending_num == 0; });
    }

    delete send_overlapped_ex;
    delete recv_overlapped_ex;

    closesocket(sock);
}

bool ClientSession::FinishIoIfClosing() {
    bool is_pending_zero = false;
    bool is_closing = false;

    {
        std::lock_guard<std::mutex> lock(io_lifecycle_mutex);

        if (closing.load() == true) {
            is_closing = true;
            if (--io_pending_num == 0) {
                is_pending_zero = true;
                
            }
        }
    }

    if (is_closing) {
        if (is_pending_zero) {
            io_lifecycle_cv.notify_all();
        }
        return true;
    }

    return false;
}

POST_IO_RESULT ClientSession::PostRecv(OVERLAPPEDEx*& ex) {
    DWORD flag = 0;
    POST_IO_RESULT res{};
    if (FinishIoIfClosing() == true) {
        res.io_finish_res = true;
        return res;
    }
    res.io_finish_res = false;

    res.io_res = WSARecv(sock, &ex->wsa_buf, 1, nullptr, &flag, &ex->overlapped, NULL);

    return res;
}

POST_IO_RESULT ClientSession::PostSend(OVERLAPPEDEx*& ex) {
    DWORD flag = 0;
    POST_IO_RESULT res{};
    if (FinishIoIfClosing() == true) {
        res.io_finish_res = true;
        return res;
    }
    res.io_finish_res = false;

    res.io_res = WSASend(sock, &ex->wsa_buf, 1, nullptr, flag, &ex->overlapped, NULL);

    return res;
}

std::shared_ptr<Packet> ClientSession::GeneratePacket(std::vector<std::byte> byte_array) const {

}
std::shared_ptr<ITask> ClientSession::HandlePacket(std::shared_ptr<Packet> packet) const {

}