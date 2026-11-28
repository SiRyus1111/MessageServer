# Packet 관련 설계

말 그대로, 패킷에 관련된 객체 / 구조체 / 열거형 등을 모아놓은 파일들이다.

- `Packet.h`
- `Packet.cpp`

## enum class PacketType

가능한 패킷의 타입을 모아놓은 열거형이다.

패킷 타입의 번호는 종류별로 10000 단위로 설정한다.
(패킷 타입을 정리하기 위함이다.)

- 에러 메시지 : 음수
- 채팅 메시지 : 0 ~ 9999
- 닉네임 메시지 : 10000 ~ 19999

## class PacketHeader

패킷의 헤더를 나타내는 객체이다.
네트워크 바이트 정렬인 것을 확실하게 나타내기 위해
`nbo` 접미사를 추가한다.

- `int32_t` `type_nbo` : 패킷의 타입(네트워크 바이트 정렬)
  - 패킷의 타입은 음수도 가능하므로 `signed`로 설정한다.
- `uint32_t` `length_nbo` : 패킷의 길이(네트워크 바이트 정렬)
  - 음수가 불가능하므로 처음부터 `unsigned`로 설정한다.
- `char[32]` `nickname` : 송신자의 닉네임(현재는 사용하지 않음)
  - 닉네임 최대 길이는 32바이트이기 때문에 닉네임 필드는 32바이트 크기이다.

패딩이 없이(1바이트 단위로) 배치되도록
`#pragma pack(push, 1)`을 사용한다.

그리고, 각 필드의 의미(호스트 바이트 정렬 값)를 반환하는
Getter 함수를 따로 둔다.

- `PacketHeader::GetType()`
- `PacketHeader::GetLength()`
- `PacketHeader::GetNickname()`

## Packet

패킷 그 자체를 나타내는 구조체이다.
기본적으로 네트워크 바이트 정렬로 헤더 / 페이로드를 다룬다.

그리고 헤더의 의미가 필요할 때는
`PacketHeader`의 전용 Getter 함수를 사용한다.

- `PacketHeader` `header` : 패킷의 헤더를 나타내는 구조체
- `std::vector<std::byte>` `payload` : 패킷의 페이로드를 나타내는 동적 배열
  - 이번 프로젝트부터 페이로드를 `std::string`이 아닌 `std::vector<std::byte>`로 나타내는 이유는,
  페이로드를 바이트열로 보기 위해서이다.
  - 물론 `std::string`도 바이트열로 볼 수 있긴 하지만,
  더 바이트열이라는 의미를 주고 싶었다.