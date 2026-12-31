#pragma once

#include <cstdint>
#include <cstring>
#include <vector>
#include <cstddef>
#include <winsock2.h>
#include "../Utility/Types.h"

#pragma comment(lib, "ws2_32.lib")

// 패킷과 관련된 상수 모음
const int HEADER_TYPE_SIZE = sizeof(int32_t);
const int HEADER_LENGTH_SIZE = sizeof(uint32_t);

const int HEADER_NICKNAME_SIZE = MAX_NICKNAME_LENGTH;
const int HEADER_SIZE = HEADER_TYPE_SIZE + HEADER_LENGTH_SIZE + HEADER_NICKNAME_SIZE;

const int32_t MAX_PACKET_SIZE = MAX_PAYLOAD_LENGTH + HEADER_SIZE;

enum class PacketType : int32_t {
	// 에러 메시지(음수)
	HEADER_ERROR = -1,

	// 채팅 메시지(0 ~)
	BROADCAST_MSG = 0,

	// 닉네임 변경 메시지(10000 ~)
	NICKNAME_CHANGE_REQUEST = 10000,
	NICKNAME_CHANGE_SUCCESS = 10001,
	NICKNAME_CHANGE_FAILED = 10002,
};

#pragma pack(push, 1)
class PacketHeader {
private:

	// nbo는 network byte order라는 뜻
	int32_t type_nbo; // 패킷 타입의 의미가 아닌 전송할 바이트열로 보기 위해 PacketType을 쓰지 않고 int32_t를 사용함. 패킷 타입으로 읽을 때 형변환 필수.
	uint32_t length_nbo;
	char nickname[HEADER_NICKNAME_SIZE];

public:
    // TODO : 추후 닉네임 입력받는거 추가
	PacketHeader(PacketType type = PacketType::BROADCAST_MSG, uint32_t length = 0) : type_nbo(0), length_nbo(0), nickname("") {
		memset(nickname, '\0', HEADER_NICKNAME_SIZE);
		type_nbo = htonl(static_cast<int32_t>(type));
		length_nbo = htonl(length);
	}

	// 함수 외부에서

	PacketType GetType() const {
		return static_cast<PacketType>(ntohl(type_nbo));
	}

	uint32_t GetLength() const {
		return ntohl(length_nbo);
	}

	// 이 함수는 원본 char*를 참조하면 안되기에 std::string 객체를 이용한다.
	std::string GetNickname() const {
		// nickname은 맨 뒤에 널문자가 포함되어있다는 보장이 없다.
		// 그렇기 때문에 HEADER_NICKNAME_SIZE + 1만큼의 배열을 따로 할당받은 후, 맨 뒤에 널문자를 임의로 추가한 후 std::string으로 변환한다.
		char nick_char[HEADER_NICKNAME_SIZE + 1]{};
		memcpy(nick_char, nickname, HEADER_NICKNAME_SIZE);
		std::string nick_str(nick_char);

		return nick_str;
	}
};
#pragma pack(pop)

struct Packet
{
	PacketHeader header;
	std::shared_ptr<std::vector<std::byte>> payload; // resize및 초기화 편의성을 위해 std::vector<std::byte> 사용 / 헤더만 복사하고 페이로드는 유지할 경우를 대비해서 shared_ptr 사용.

	Packet() {
		payload = std::make_shared<std::vector<std::byte>>();
	}
};