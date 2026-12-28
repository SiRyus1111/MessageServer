#include "IOCPCore.h"
#include "../Session/ClientSession.h"

void IOCPCore::IoThread() {
	DWORD bytes = 0;
	OVERLAPPED* overlapped{};
	SOCKET sock;
	DWORD flag = 0;
	OVERLAPPEDEx* overlapped_ex;
	ULONG_PTR unused_com_key{};
	while (true) {
		BOOL CP_pop_res = GetQueuedCompletionStatus(ComPort, &bytes, &unused_com_key, &overlapped, INFINITE);

		// TODO : CP_pop_res에 따른 예외 처리
		if (CP_pop_res == FALSE && overlapped == nullptr) {
			LineLogger::GetInstance().WriteLog("[GQCS() Error] GQCS() Failed. ThreadID : ", std::this_thread::get_id());
			// TODO : ThreadPool에 CloseClientTask PushTask() 하기
			continue;
		}

		overlapped_ex = reinterpret_cast<OVERLAPPEDEx*>(overlapped);
		std::shared_ptr<ClientSession> session = std::move(overlapped_ex->owner); // overlapped_ex->owner == nullptr
		sock = session->GetSock();

		if (CP_pop_res == FALSE && overlapped != nullptr) {
			int err_code = WSAGetLastError();
			LineLogger::GetInstance().WriteLog("[GQCS() Error] I/O Failed. ThreadID : ", std::this_thread::get_id() ,", ErrorCode : ", err_code);
			overlapped_ex->owner.reset();
			// TODO : ThreadPool에 CloseClientTask PushTask() 하기
			continue;
		}

		// TODO : I/O가 완료되면 실행할 코드 작성
		if (overlapped_ex->io_info == IO_INFO::HEADER_RECV) {
			if (overlapped_ex->wsa_buf.len > bytes) {
				if (bytes == 0) {
					// TODO : 상대의 연결 종료에 대한 오류 처리
					continue;
				}
				overlapped_ex->io_info = IO_INFO::HEADER_RECV;
				overlapped_ex->wsa_buf.len -= bytes;
				overlapped_ex->wsa_buf.buf += bytes;
				overlapped_ex->overlapped = OVERLAPPED{};
				
				bool recv_res = session->PostRecv(*overlapped_ex);

				if (recv_res == false) {
					// TODO : 예외처리
					continue;
				}
				
			}
			else {
				PacketHeader* header = reinterpret_cast<PacketHeader*>(overlapped_ex->buffer.data());
				overlapped_ex->io_info = IO_INFO::PAYLOAD_RECV;
				overlapped_ex->wsa_buf.len = header->GetLength();
				if (header->GetLength() > MAX_PAYLOAD_LENGTH) {
					// TODO : 페이로드 길이 초과에 대한 오류 처리
					continue;
				}
				if (overlapped_ex->wsa_buf.len == 0) {
					// TODO : 페이로드 길이가 0일 때에 대한 예외 상황 처리
					continue;
				}
				overlapped_ex->buffer.resize(sizeof(PacketHeader) + header->GetLength());
				overlapped_ex->wsa_buf.buf = reinterpret_cast<char*>(overlapped_ex->buffer.data()) + sizeof(PacketHeader);
				overlapped_ex->overlapped = OVERLAPPED{};
			 
				bool recv_res = session->PostRecv(*overlapped_ex);

				if (recv_res == false) {
					// TODO : 예외 처리
					continue;
				}
			}
		}
		else if (overlapped_ex->io_info == IO_INFO::PAYLOAD_RECV) {
			if (overlapped_ex->wsa_buf.len > bytes) {
				if (bytes == 0) {
					// TODO : 상대의 연결 종료에 대한 오류 처리
					continue;
				}
				overlapped_ex->io_info = IO_INFO::PAYLOAD_RECV;
				overlapped_ex->wsa_buf.len -= bytes;
				overlapped_ex->wsa_buf.buf += bytes;
				overlapped_ex->overlapped = OVERLAPPED{};

				bool recv_res = session->PostRecv(*overlapped_ex);

				if (recv_res == false) {
					// TODO : 예외 처리
					continue;
				}
			}
			else {
				std::shared_ptr<Packet> packet = session->GeneratePacket(overlapped_ex->buffer);
				std::shared_ptr<ITask> task = session->HandlePacket(packet);
				// TODO : ThreadPool::PushTask()를 호출하기 위해 IOCPCore와 ThreadPool을 이어야 함..

				overlapped_ex->io_info = IO_INFO::HEADER_RECV;
				overlapped_ex->wsa_buf.len = sizeof(PacketHeader);
				overlapped_ex->buffer.resize(sizeof(PacketHeader));
				overlapped_ex->wsa_buf.buf = reinterpret_cast<char*>(overlapped_ex->buffer.data());
				overlapped_ex->overlapped = OVERLAPPED{};

				bool recv_res = session->PostRecv(*overlapped_ex);

				if (recv_res == false) {
					// TODO : 예외 처리
					continue;
				}
			}
		}
		else if (overlapped_ex->io_info == IO_INFO::PACKET_SEND) {
			if (overlapped_ex->wsa_buf.len > bytes) {
				if (bytes == 0) {
					// TODO : 상대의 연결 종료에 대한 오류 처리
					continue;
				}
				overlapped_ex->io_info = IO_INFO::PACKET_SEND;
				overlapped_ex->wsa_buf.len -= bytes;
				overlapped_ex->wsa_buf.buf += bytes;
				overlapped_ex->overlapped = OVERLAPPED{};

				bool send_res = session->PostSend(*overlapped_ex);

				if (send_res == false) {
					// TODO : 예외 처리
					continue;
				}
			}
			else {
				if (!session->TryGetNextSendPacket(overlapped_ex->buffer)) {
					continue;
				}

				overlapped_ex->io_info = IO_INFO::PACKET_SEND;
				overlapped_ex->wsa_buf.len = overlapped_ex->buffer.size();
				overlapped_ex->wsa_buf.buf = reinterpret_cast<char*>(overlapped_ex->buffer.data());
				overlapped_ex->overlapped = OVERLAPPED{};

				bool send_res = session->PostSend(*overlapped_ex);
				
				if (send_res == false) {
					// TODO : 예외 처리
					continue;
				}
			}
		}
		else {
			// TODO : 예외 처리
		}
	}
}