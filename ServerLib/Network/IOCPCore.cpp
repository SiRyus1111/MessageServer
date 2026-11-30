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

		if (overlapped_ex->SR_check == SEND) {

		}
		else if (overlapped_ex->SR_check == RECV) {

		}
		else {
			// 예외 처리
		}
	}
}