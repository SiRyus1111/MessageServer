#include "IOCPCore.h"
#include "../Session/ClientSession.h"

void IOCPCore::IoThread() {
	DWORD bytes = 0;
	OVERLAPPED* overlapped{};
	SOCKET sock;
	DWORD flag = 0;
	while (true) {
		BOOL CP_pop_res = GetQueuedCompletionStatus(ComPort, &bytes, nullptr, &overlapped, INFINITE);

		// TODO : CP_pop_res에 따른 예외 처리
		if (CP_pop_res == FALSE) {
			if (overlapped == nullptr) {

			}
			else {

			}
		}

		OVERLAPPEDEx* overlapped_ex = reinterpret_cast<OVERLAPPEDEx*>(overlapped);
		sock = overlapped_ex->owner->GetSock();

		// TODO : I/O가 완료되면 실행할 코드 작성
		if (overlapped_ex->io_info == IO_INFO::HEADER_RECV) {
			if (overlapped_ex->wsa_buf.len > bytes) {
				if (bytes == 0) {
					// TODO : 상대의 연결 종료에 대한 오류 처리
				}
				overlapped_ex->io_info = IO_INFO::HEADER_RECV;
				overlapped_ex->wsa_buf.len -= bytes;
				overlapped_ex->wsa_buf.buf += bytes;
				overlapped_ex->overlapped = OVERLAPPED{};
				
				int recv_res = WSARecv(sock, &overlapped_ex->wsa_buf, 1, nullptr, &flag, &overlapped_ex->overlapped, NULL);
				if (recv_res == SOCKET_ERROR) {
					if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
						// TODO : WSARecv() 실패에 대한 오류 처리(단순 실패(WSA_IO_PENDING) 아님)
					}
				}
				
			}
			else {
				PacketHeader* header = reinterpret_cast<PacketHeader*>(overlapped_ex->buffer.data());
				overlapped_ex->io_info = IO_INFO::PAYLOAD_RECV;
				overlapped_ex->wsa_buf.len = header->GetLength();
				if (overlapped_ex->wsa_buf.len > MAX_PAYLOAD_LENGTH) {
					// TODO : 페이로드 길이 초과에 대한 오류 처리
				}
				if (overlapped_ex->wsa_buf.len == 0) {
					// TODO : 페이로드 길이가 0일 때에 대한 예외 상황 처리
				}
				overlapped_ex->buffer.resize(sizeof(PacketHeader) + header->GetLength());
				overlapped_ex->wsa_buf.buf = reinterpret_cast<char*>(overlapped_ex->buffer.data()) + sizeof(PacketHeader);
				overlapped_ex->overlapped = OVERLAPPED{};
			 
				int recv_res = WSARecv(sock, &overlapped_ex->wsa_buf, 1, nullptr, &flag, &overlapped_ex->overlapped, NULL);
				if (recv_res == SOCKET_ERROR) {
					if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
						// TODO : WSARecv() 실패에 대한 오류 처리
					}
				}
			}
		}
		else if (overlapped_ex->io_info == IO_INFO::PAYLOAD_RECV) {
			if (overlapped_ex->wsa_buf.len > bytes) {
				if (bytes == 0) {
					// TODO : 상대의 연결 종료에 대한 오류 처리
				}
				overlapped_ex->io_info = IO_INFO::PAYLOAD_RECV;
				overlapped_ex->wsa_buf.len -= bytes;
				overlapped_ex->wsa_buf.buf += bytes;
				overlapped_ex->overlapped = OVERLAPPED{};

				int recv_res = WSARecv(sock, &overlapped_ex->wsa_buf, 1, nullptr, &flag, &overlapped_ex->overlapped, NULL);
				if (recv_res == SOCKET_ERROR) {
					if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
						// TODO : WSARecv() 실패에 대한 오류 처리
					}
				}
			}
			else {
				std::shared_ptr<Packet> packet = overlapped_ex->owner->GeneratePacket(overlapped_ex->buffer);
				std::shared_ptr<ITask> task = overlapped_ex->owner->HandlePacket(packet);
				// TODO : ThreadPool::PushTask()를 호출하기 위해 IOCPCore와 ThreadPool을 이어야 함..

				overlapped_ex->io_info = IO_INFO::HEADER_RECV;
				overlapped_ex->wsa_buf.len = sizeof(PacketHeader);
				overlapped_ex->buffer.resize(sizeof(PacketHeader));
				overlapped_ex->wsa_buf.buf = reinterpret_cast<char*>(overlapped_ex->buffer.data());
				overlapped_ex->overlapped = OVERLAPPED{};

				int recv_res = WSARecv(sock, &overlapped_ex->wsa_buf, 1, nullptr, &flag, &overlapped_ex->overlapped, NULL);
				if (recv_res == SOCKET_ERROR) {
					if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
						// TODO : WSARecv() 실패에 대한 오류 처리
					}
				}
			}
		}
		else if (overlapped_ex->io_info == IO_INFO::PACKET_SEND) {
			if (overlapped_ex->wsa_buf.len > bytes) {
				if (bytes == 0) {
					// TODO : 상대의 연결 종료에 대한 오류 처리
				}
				overlapped_ex->io_info = IO_INFO::PACKET_SEND;
				overlapped_ex->wsa_buf.len -= bytes;
				overlapped_ex->wsa_buf.buf += bytes;
				overlapped_ex->overlapped = OVERLAPPED{};

				int send_res = WSASend(sock, &overlapped_ex->wsa_buf, 1, nullptr, flag, &overlapped_ex->overlapped, NULL);
				if (send_res == SOCKET_ERROR) {
					if (int error_code = WSAGetLastError(); error_code != WSA_IO_PENDING) {
						// TODO : WSASend() 실패에 대한 오류 처리
					}
				}
			}
			else {
				// 여기 무슨 코드 써야하지? 다 보낸 경우인데..
			}
		}
		else {
			// 예외 처리
		}
	}
}