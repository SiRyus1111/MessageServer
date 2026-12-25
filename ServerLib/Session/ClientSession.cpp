#include "ClientSession.h"
#include "../Network/IOCPCore.h"

void ClientSession::SendPacket(std::shared_ptr<Packet> packet) {
    std::vector<std::byte> byte_array;
    byte_array.resize(sizeof(PacketHeader) + packet->header.GetLength());

    memcpy(byte_array.data(), &packet->header, sizeof(PacketHeader));
    memcpy(byte_array.data() + sizeof(PacketHeader), packet->payload->data(), packet->header.GetLength());

    std::unique_lock<std::mutex> lock(send_mutex);
    if (is_sending == true) {
        send_queue.push(std::move(byte_array));
    }
    else {
        is_sending = true;
        lock.unlock(); // 이게 맞나? 맞을 것 같긴 한데..

        OVERLAPPEDEx* ex = &send_overlapped_ex;
        ex->buffer = std::move(byte_array);
        ex->io_info = IO_INFO::PACKET_SEND;
        ex->overlapped = OVERLAPPED{};
        ex->wsa_buf.buf = reinterpret_cast<char*>(ex->buffer.data());
        ex->wsa_buf.len = ex->buffer.size();
        
        bool res = PostSend(*ex);

        if (res == false) {
            // TODO : PostSend() == false일 때 예외 처리
        }
    }

    return;
}
bool ClientSession::TryGetNextSendPacket(std::vector<std::byte>& buffer) {
    {
        std::lock_guard<std::mutex> lock(send_mutex);
        if (send_queue.empty()) {
            return false;
        }
        else {
            is_sending = false;
            buffer = std::move(send_queue.front());
            send_queue.pop();
            return true;
        }
    }
}

std::shared_ptr<Packet> ClientSession::GeneratePacket(std::vector<std::byte> byte_array) const {

}
std::shared_ptr<ITask> ClientSession::HandlePacket(std::shared_ptr<Packet> packet) const {

}

bool ClientSession::PostRecv(OVERLAPPEDEx& ex) {
    DWORD flag = 0;

    {
        std::lock_guard<std::mutex> lock(io_lifecycle_mutex);

        if (closing.load() == true) {
            ex.owner.reset();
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
            ex.owner.reset();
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

bool ClientSession::TryToClose() {
    bool expected = false;
    bool desired = true;

    {
        std::lock_guard<std::mutex> lock(io_lifecycle_mutex);
        if (!closing.compare_exchange_strong(expected, desired)) { // closing을 true로 바꿈
            return false;
        }
    }
    CancelIoEx((HANDLE) sock, nullptr);

    closesocket(sock);

    return true;
}