#include <iostream>
#include <Winsock2.h>
#include <WS2tcpip.h>
#include <string>

#include "Packet/Packet.h"

const char* SERVER_IP = "127.0.0.1"; // 루프백 주소

int success_count = 0;

int main() {
	WSADATA wsa;
	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
		std::cout << "WSAStartup() Failed. errCode : " << WSAGetLastError() << '\n';
		return 1;
	}
	std::cout << "WSAStartup() Success.\n";

	SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (sock == INVALID_SOCKET) {
		std::cout << "socket() Failed. errCode : " << WSAGetLastError() << '\n';
		WSACleanup();
		return 1;
	}
	std::cout << "socket() Success.\n";

	sockaddr_in addr{};
	addr.sin_family = AF_INET;
	addr.sin_port = htons(SERVER_PORT);
	uint32_t server_addr;
	if (inet_pton(AF_INET, SERVER_IP, &server_addr) != 1) {
		std::cout << "inet_pton() Failed. errCode : " << WSAGetLastError() << '\n';
		closesocket(sock);
		WSACleanup();
		return 1;
	}
	addr.sin_addr.s_addr = server_addr;

	if (connect(sock, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
		std::cout << "connect() Failed. errCode : " << WSAGetLastError() << '\n';
		closesocket(sock);
		WSACleanup();
		return 1;
	}
	std::cout << "connect() Success.\n";

	// 1. 입력을 받는다.
	// 2. 헤더를 만들고 입력받은 것들을 페이로드로 복사한다.
	// 3. 헤더를 송신한다.
	// 4. 페이로드를 송신한다.
	// 5. 헤더를 수신한다.
	// 6. 헤더를 읽은 정보를 바탕으로 페이로드를 수신한다.
	// 7. 메시지를 출력한다.

	for (int i = 0; i < 10000; i++) {
		std::string input = "TEST MESSAGE ";
		input += std::to_string(i);
		PacketHeader header(PacketType::BROADCAST_MSG, input.size());

		int header_sent_bytes = 0;
		int header_send_bytes = sizeof(PacketHeader);
		
		while (header_send_bytes != 0) {
			int send_res = send(sock, (char*)&header + header_sent_bytes, header_send_bytes , 0);
			if (send_res == SOCKET_ERROR) {
				std::cout << "send() failed. errCode : " << WSAGetLastError() << '\n';
				closesocket(sock);
				WSACleanup();
				return 1;
			}
			
			header_sent_bytes += send_res;
			header_send_bytes -= send_res;
		}
		std::cout << "header send() success. bytes : " << header_sent_bytes << '\n';

		int payload_sent_bytes = 0;
		int payload_send_bytes = header.GetLength();

		while (payload_send_bytes != 0) {
			int send_res = send(sock, (char*)input.data() + payload_sent_bytes, payload_send_bytes, 0);
			if (send_res == SOCKET_ERROR) {
				std::cout << "send() failed. errCode : " << WSAGetLastError() << '\n';
				closesocket(sock);
				WSACleanup();
				return 1;
			}

			payload_sent_bytes += send_res;
			payload_send_bytes -= send_res;
		}

		std::cout << "payload send() success. bytes : " << payload_sent_bytes << '\n';

		PacketHeader recv_header{};
		
		int header_recvd_bytes = 0;
		int header_recv_bytes = sizeof(PacketHeader);

		while (header_recv_bytes != 0) {
			int recv_res = recv(sock, (char*)&recv_header + header_recvd_bytes, header_recv_bytes, 0);
			if (recv_res == SOCKET_ERROR) {
				std::cout << "recv() Failed. errCode : " << WSAGetLastError() << '\n';
				closesocket(sock);
				WSACleanup();
				return 1;
			}
			else if (recv_res == 0) {
				std::cout << "server Disconnect.\n";
				closesocket(sock);
				WSACleanup();
				return 1;
			}

			header_recvd_bytes += recv_res;
			header_recv_bytes -= recv_res;
		}

		std::cout << "header recv() success. bytes : " << header_recvd_bytes << '\n';

		int payload_recvd_bytes = 0;
		int payload_recv_bytes = recv_header.GetLength();

		std::string buffer;
		buffer.resize(payload_recv_bytes);

		while (payload_recv_bytes != 0) {
			int recv_res = recv(sock, (char*)buffer.data() + payload_recvd_bytes, payload_recv_bytes, 0);
			if (recv_res == SOCKET_ERROR) {
				std::cout << "recv() Failed. errCode : " << WSAGetLastError() << '\n';
				closesocket(sock);
				WSACleanup();
				return 1;
			}
			else if (recv_res == 0) {
				std::cout << "server Disconnect.\n";
				
				closesocket(sock);
				WSACleanup();
				return 1;
			}

			payload_recvd_bytes += recv_res;
			payload_recv_bytes -= recv_res;
		}

		std::cout << "payload recv() success. bytes : " << payload_recvd_bytes << '\n';

		std::cout << "[Echo] " << buffer << '\n';

		if (buffer != input) {
			std::cout << "[Fail] \n";
			break;
		}
		else {
			success_count++;
		}
	}
	std::cout << "성공: " << success_count << " / 10000\n";

	closesocket(sock);
	WSACleanup();

	return 0;
	
}