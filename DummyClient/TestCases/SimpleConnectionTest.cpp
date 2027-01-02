#include <iostream>
#include <Winsock2.h>
#include <WS2tcpip.h>
#include <string>

#include "Packet/Packet.h"
#include "Utility/Types.h"

#include "../TestScenarios.h"

int RunSimpleConnectionTest() {
	WSADATA wsa;
	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
		std::cout << "WSAStartup() Failed. errCode : " << WSAGetLastError() << '\n';
		return 1;
	}
	std::cout << "WSAStartup() Success.\n";

	sockaddr_in addr{};
	addr.sin_family = AF_INET;
	addr.sin_port = htons(SERVER_PORT);
	uint32_t server_addr;
	if (inet_pton(AF_INET, SERVER_IP, &server_addr) != 1) {
		std::cout << "inet_pton() Failed. errCode : " << WSAGetLastError() << '\n';
		WSACleanup();
		return 1;
	}
	addr.sin_addr.s_addr = server_addr;

	for (int i = 0; i < 10000; i++) {
		SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (sock == INVALID_SOCKET) {
			std::cout << "socket() Failed. errCode : " << WSAGetLastError() << '\n';
			WSACleanup();
			return 1;
		}
		std::cout << "socket() Success.\n";

        if (connect(sock, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
		    std::cout << "connect() Failed. errCode : " << WSAGetLastError() << '\n';
		    closesocket(sock);
		    WSACleanup();
		    return 1;
	    }
	    std::cout << "connect() Success.\n";

	    closesocket(sock);

	    std::cout << "closesocket() Success.\n";
	}

	
	WSACleanup();
}