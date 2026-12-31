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
		if (closing.load() == true) {
			return;
		}
		if (CP_pop_res == FALSE && overlapped == nullptr) {
			int err_code = GetLastError();
			LineLogger::GetInstance().WriteLog("[GQCS() Error] GQCS() Failed. ThreadID : ", std::this_thread::get_id(), ", ErrorCode : ", err_code);
			continue;
		}

		overlapped_ex = reinterpret_cast<OVERLAPPEDEx*>(overlapped);
		std::shared_ptr<ClientSession> session = std::move(overlapped_ex->owner); // overlapped_ex->owner == nullptr
		sock = session->GetSock();

		if (CP_pop_res == FALSE && overlapped != nullptr) {
			int err_code = WSAGetLastError();
			LineLogger::GetInstance().WriteLog("[GQCS() Error] I/O Failed. ThreadID : ", std::this_thread::get_id() ,", ErrorCode : ", err_code);
			overlapped_ex->owner.reset();
			// ThreadPool에 CloseClientTask PushTask() 하기
			session->TryToClose();
			continue;
		}

		if (overlapped_ex->io_info == IO_INFO::HEADER_RECV) {
			if (overlapped_ex->wsa_buf.len > bytes) {
				if (bytes == 0) {
					// TODO : 상대의 연결 종료에 대한 오류 처리
					LineLogger::GetInstance().WriteLog("[Disconnect] Client disconnected when header recv. SessionID : ", session->GetID());
					// ThreadPool에 CloseClientTask PushTask() 하기
					session->TryToClose();
					continue;
				}
				overlapped_ex->io_info = IO_INFO::HEADER_RECV;
				overlapped_ex->wsa_buf.len -= bytes;
				overlapped_ex->wsa_buf.buf += bytes;
				overlapped_ex->overlapped = OVERLAPPED{};
				
				bool recv_res = session->PostRecv(*overlapped_ex);

				if (recv_res == false) {
					// TODO : 예외처리
					LineLogger::GetInstance().WriteLog("[Recv Error] Asynchronous recv function Failed.");
					// ThreadPool에 CloseClientTask PushTask() 하기
					session->TryToClose();
					continue;
				}
				
			}
			else {
				PacketHeader* header = reinterpret_cast<PacketHeader*>(overlapped_ex->buffer.data());
				overlapped_ex->io_info = IO_INFO::PAYLOAD_RECV;
				overlapped_ex->wsa_buf.len = header->GetLength();
				if (header->GetLength() > MAX_PAYLOAD_LENGTH) {
					// TODO : 페이로드 길이 초과에 대한 오류 처리
					LineLogger::GetInstance().WriteLog("[Protocol Error] Payload length invalid. SessionID : ", session->GetID(), ", Length : ", header->GetLength());
					// ThreadPool에 CloseClientTask PushTask() 하기
					session->TryToClose();
					continue;
				}
				if (overlapped_ex->wsa_buf.len == 0) {
					// TODO : 페이로드 길이가 0일 때에 대한 예외 상황 처리
					// 여기는 에코 서버 단계에서는 예외 처리 하지 않음.
					// (페이로드 길이가 0인 패킷이 존재하지 않는다고 가정.)
					session->TryToClose(); // 이건 진짜로 임시 처리임..
					continue;
				}
				overlapped_ex->buffer.resize(sizeof(PacketHeader) + header->GetLength());
				overlapped_ex->wsa_buf.buf = reinterpret_cast<char*>(overlapped_ex->buffer.data()) + sizeof(PacketHeader);
				overlapped_ex->overlapped = OVERLAPPED{};
			 
				bool recv_res = session->PostRecv(*overlapped_ex);

				if (recv_res == false) {
					// TODO : 예외 처리
					LineLogger::GetInstance().WriteLog("[Recv Error] Asynchronous recv function Failed.");
					// ThreadPool에 CloseClientTask PushTask() 하기
					session->TryToClose();
					continue;
				}
			}
		}
		else if (overlapped_ex->io_info == IO_INFO::PAYLOAD_RECV) {
			if (overlapped_ex->wsa_buf.len > bytes) {
				if (bytes == 0) {
					// TODO : 상대의 연결 종료에 대한 오류 처리
					LineLogger::GetInstance().WriteLog("[Disconnect] Client disconnected when payload recv. SessionID : ", session->GetID());
					// ThreadPool에 CloseClientTask PushTask() 하기
					session->TryToClose();
					continue;
				}
				overlapped_ex->io_info = IO_INFO::PAYLOAD_RECV;
				overlapped_ex->wsa_buf.len -= bytes;
				overlapped_ex->wsa_buf.buf += bytes;
				overlapped_ex->overlapped = OVERLAPPED{};

				bool recv_res = session->PostRecv(*overlapped_ex);

				if (recv_res == false) {
					// TODO : 예외 처리
					LineLogger::GetInstance().WriteLog("[Recv Error] Asynchronous recv function Failed.");
					// ThreadPool에 CloseClientTask PushTask() 하기
					session->TryToClose();
					continue;
				}
			}
			else {
				std::shared_ptr<Packet> packet = session->GeneratePacket(overlapped_ex->buffer);
				session->HandlePacket(packet);
				// TODO : ThreadPool::PushTask()를 호출하기 위해 IOCPCore와 ThreadPool을 이어야 함..

				overlapped_ex->io_info = IO_INFO::HEADER_RECV;
				overlapped_ex->wsa_buf.len = sizeof(PacketHeader);
				overlapped_ex->buffer.resize(sizeof(PacketHeader));
				overlapped_ex->wsa_buf.buf = reinterpret_cast<char*>(overlapped_ex->buffer.data());
				overlapped_ex->overlapped = OVERLAPPED{};

				bool recv_res = session->PostRecv(*overlapped_ex);

				if (recv_res == false) {
					// TODO : 예외 처리
					LineLogger::GetInstance().WriteLog("[Recv Error] Asynchronous recv function Failed.");
					// ThreadPool에 CloseClientTask PushTask() 하기
					session->TryToClose();
					continue;
				}
			}
		}
		else if (overlapped_ex->io_info == IO_INFO::PACKET_SEND) {
			if (overlapped_ex->wsa_buf.len > bytes) {
				if (bytes == 0) {
					// TODO : 상대의 연결 종료에 대한 오류 처리
					LineLogger::GetInstance().WriteLog("[Disconnect] Client disconnected when packet send. SessionID : ", session->GetID());
					// ThreadPool에 CloseClientTask PushTask() 하기
					session->TryToClose();
					continue;
				}
				overlapped_ex->io_info = IO_INFO::PACKET_SEND;
				overlapped_ex->wsa_buf.len -= bytes;
				overlapped_ex->wsa_buf.buf += bytes;
				overlapped_ex->overlapped = OVERLAPPED{};

				bool send_res = session->PostSend(*overlapped_ex);

				if (send_res == false) {
					// TODO : 예외 처리
					LineLogger::GetInstance().WriteLog("[Send Error] Asynchronous send function Failed.");
					// ThreadPool에 CloseClientTask PushTask() 하기
					session->TryToClose();
					continue;
				}
			}
			else {
				if (!session->TryGetNextSendPacket(overlapped_ex->buffer)) {
					// 이건 예외 상황이 아님
					continue;
				}

				overlapped_ex->io_info = IO_INFO::PACKET_SEND;
				overlapped_ex->wsa_buf.len = overlapped_ex->buffer.size();
				overlapped_ex->wsa_buf.buf = reinterpret_cast<char*>(overlapped_ex->buffer.data());
				overlapped_ex->overlapped = OVERLAPPED{};

				bool send_res = session->PostSend(*overlapped_ex);
				
				if (send_res == false) {
					// TODO : 예외 처리
					LineLogger::GetInstance().WriteLog("[Send Error] Asynchronous send function Failed.");
					// ThreadPool에 CloseClientTask PushTask() 하기
					session->TryToClose();
					continue;
				}
			}
		}
		else {
			// TODO : 예외 처리
			LineLogger::GetInstance().WriteLog("[OverlappedEx Error] IO_INFO Invalid. SessionID : ", session->GetID());
			// ThreadPool에 CloseClientTask PushTask() 하기
			session->TryToClose();
		}
	}
}