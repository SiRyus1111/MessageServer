#include "Server.h"

void Server::CloseServer(SOCKET server_sock) {
	closesocket(server_sock);
	WSACleanup();
}

void Server::ServerRun() {
	WSADATA wsa;
	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
		LineLogger::GetInstance().WriteLog("[Server Initialize Error] WSAStartup() Failed.");
		return;
	}
	LineLogger::GetInstance().WriteLog("[Server Initialize] WSAStartup() Success.");

	SOCKET server_sock = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);
	if (server_sock == INVALID_SOCKET) {
		int err = WSAGetLastError();
		LineLogger::GetInstance().WriteLog("[Server Initialize Error] WSASocket() Failed. ErrorCode : ", err);
		WSACleanup();
		return;
	}
	LineLogger::GetInstance().WriteLog("[Server Initialize] WSASocket() Success.");

	u_long nonblocking = 1;
	if (ioctlsocket(server_sock, FIONBIO, &nonblocking) == SOCKET_ERROR) {
		int err = WSAGetLastError();
		LineLogger::GetInstance().WriteLog("[Server Initialize Error] iocltsocket() Failed. ErrorCode : ", err);
		CloseServer(server_sock);
		return;
	}
	LineLogger::GetInstance().WriteLog("[Server Initialize] ioctlsocket() Success.");

	// TODO : 여기서 스레드 풀도 생성
	IOCPCore IOCP_core(IO_THREAD_NUM);
	std::shared_ptr<Manager> client_manager = std::make_shared<Manager>();

	sockaddr_in server_addr{};
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(SERVER_PORT);
	server_addr.sin_addr.s_addr = htonl(INADDR_ANY);

	if (bind(server_sock, reinterpret_cast<sockaddr*>(&server_addr), sizeof(server_addr)) == SOCKET_ERROR) {
		int err = WSAGetLastError();
		LineLogger::GetInstance().WriteLog("[Server Initialize Error] bind() Failed. ErrorCode : ", err);
		CloseServer(server_sock);
		return;
	}
	LineLogger::GetInstance().WriteLog("[Server Initialize] bind() Success.");

	if (listen(server_sock, SOMAXCONN) == SOCKET_ERROR) {
		int err = WSAGetLastError();
		LineLogger::GetInstance().WriteLog("[Server Initialize Error] listen() Failed. ErrorCode : ", err);
		CloseServer(server_sock);
		return;
	}
	LineLogger::GetInstance().WriteLog("[Server Initialize] listen() Success.");
	LineLogger::GetInstance().WriteLog("[Server Initialize Complete] yes!");

	SessionID current_session_id = INITIAL_SESSION_ID;

	while (true) {
		sockaddr_in client_addr{};
		int addr_len = sizeof(client_addr);
		SOCKET client_sock{};
		while (true) {
			client_sock = accept(server_sock, reinterpret_cast<sockaddr*>(&client_addr), &addr_len);
			if (client_sock != INVALID_SOCKET) {

				break;
			}
			else {
				int err = WSAGetLastError();
				if (err != WSAEWOULDBLOCK) {
					LineLogger::GetInstance().WriteLog("[Accept Error] accept() Failed. ErrorCode : ", err);
					CloseServer(server_sock);
					return;
				}
				Sleep(50);
			}
		}

		if (!IOCP_core.RegisterSocket(client_sock)) {
			closesocket(client_sock); // 이거 이렇게 해도 괜찮나?
			continue;
		}

		std::shared_ptr<ClientSession> client_session = std::make_shared<ClientSession>(client_sock, current_session_id);
		current_session_id++;
		LineLogger::GetInstance().WriteLog("[Connected] Client Connected. SessionID : ", client_session->GetID());

		// 매니저에 등록
		client_session->RegisterToManager(client_manager);

		// PostRecv() 실행?
		OVERLAPPEDEx& ex = client_session->GetOriginalRecvOverlappedEx();
		ex.io_info = IO_INFO::HEADER_RECV;
		ex.buffer.resize(sizeof(PacketHeader));
		ex.overlapped = OVERLAPPED{};
		ex.wsa_buf.len = sizeof(PacketHeader);
		ex.wsa_buf.buf = reinterpret_cast<char*>(ex.buffer.data());

		client_session->PostRecv(ex);
	}
}