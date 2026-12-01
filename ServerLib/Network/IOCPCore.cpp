#include "IOCPCore.h"

void IOCPCore::IoThread() {
	ClientSession* com_key;
	int bytes;
	OVERLAPPED* overlapped{};
	SOCKET sock;
	while (true) {
		GetQueuedCompletionStatus(ComPort, (DWORD*) &bytes, (unsigned long long*) com_key, &overlapped, INFINITE);
		sock = com_key->GetSock();

		// reinterpret_cast 존나 강력하네ㅋㅋ
		OVERLAPPEDEx* overlapped_ex = static_cast<OVERLAPPEDEx*>(overlapped);

		// TODO : I/O가 완료되면 실행할 코드 작성
		if (overlapped_ex->io_info == IO_INFO::HEADER_RECV) {

		}
		else if (overlapped_ex->io_info == IO_INFO::PAYLOAD_RECV) {

		}
		else if (overlapped_ex->io_info == IO_INFO::PACKET_SEND) {

		}
		else {
			// 예외 처리
		}
	}
}