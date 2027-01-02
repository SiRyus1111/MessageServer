#include "ClientSession.h"

#include "../Network/IOCPCore.h"
#include "../Manager/Manager.h"

bool ClientSession::SendPacket(std::shared_ptr<Packet> packet) {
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
            lock.lock();
            is_sending = false;
            return false;
        }
    }

    return true;
}
bool ClientSession::TryGetNextSendPacket(std::vector<std::byte>& buffer) {
    {
        std::lock_guard<std::mutex> lock(send_mutex);
        if (send_queue.empty()) {
            is_sending = false;
            return false;
        }
        else {
            buffer = std::move(send_queue.front());
            send_queue.pop();
            return true;
        }
    }
}

std::shared_ptr<Packet> ClientSession::GeneratePacket(std::vector<std::byte>& byte_array) const {
    std::shared_ptr<Packet> packet = std::make_shared<Packet>();

    Stream stream;
    stream.SetBuffer(byte_array);

    stream.Read(reinterpret_cast<char*>(&packet->header), sizeof(PacketHeader));

    uint32_t payload_length = packet->header.GetLength();

    packet->payload->resize(payload_length);
    stream.Read(reinterpret_cast<char*>(packet->payload->data()), payload_length);

    return packet;
}

// TODO : 이 함수 제대로 쓰기
void ClientSession::HandlePacket(std::shared_ptr<Packet> packet) {
    PacketType type = packet->header.GetType();

    switch (type) {
        case PacketType::BROADCAST_MSG: {
            // std::string string;
            // string.resize(packet->header.GetLength());
            // memcpy(string.data(), packet->payload->data(), packet->header.GetLength());
            // LineLogger::GetInstance().WriteLog("[Client Message] ", string);
            bool send_res = SendPacket(packet);
            if (send_res == false) {
                TryToClose();
            }
            break;
        }
        case PacketType::HEADER_ERROR: {
            break;
        }
    }
    
}

bool ClientSession::PostRecv(OVERLAPPEDEx& ex) {
    DWORD flag = 0;

    {
        std::lock_guard<std::mutex> lock(io_lifecycle_mutex);

        if (closing.load() == true) {
            ex.owner.reset();
            LineLogger::GetInstance().WriteLog("[I/O Terminated] I/O Terminate because Session is closed. SessionID : ", id);
            return false;
        }

        ex.owner = shared_from_this();

        int res = WSARecv(sock, &ex.wsa_buf, 1, nullptr, &flag, &ex.overlapped, NULL);
        if (res == SOCKET_ERROR) {
            if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                LineLogger::GetInstance().WriteLog("[I/O Terminated] I/O Terminate because I/O is Failed. SessionID : ", id, ", ErrorCode : ", error_code);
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
            LineLogger::GetInstance().WriteLog("[I/O Terminated] I/O Terminate because Session is closed. SessionID : ", id);
            ex.owner.reset();
            return false;
        }

        ex.owner = shared_from_this();

        int res = WSASend(sock, &ex.wsa_buf, 1, nullptr, flag, &ex.overlapped, NULL);
        if (res == SOCKET_ERROR) {
            if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
                LineLogger::GetInstance().WriteLog("[I/O Terminated] I/O Terminate because I/O is Failed. SessionID : ", id, ", ErrorCode : ", error_code);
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
    LineLogger::GetInstance().WriteLog("[Session Closing] Session is Closing.. SessionID : ", id);

    CancelIoEx((HANDLE) sock, nullptr);

    if (auto manager_sp = manager_wp.lock()) {
        manager_sp->RemoveClient(id);
    }

    closesocket(sock);

    LineLogger::GetInstance().WriteLog("[Session Closed] Session Successfully Closed. SessionID : ", id);

    return true;
}

void ClientSession::RegisterToManager(std::shared_ptr<Manager> manager_sp) {
    manager_wp = manager_sp;

    manager_sp->RegisterClient(shared_from_this(), id);
}