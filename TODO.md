# TODO

- 각 객체의 스코프에 따라 접근하는 방법 생각해보기.
- `OVERLAPPEDEx`객체의 생존 방법 생각해보기.
- 패킷의 정당성 검사는 언제 하지?
- 송 / 수신 버퍼를 `shared_ptr`로 복사하지 않고 설정할 수는 없을까?
- `PacketHeader` 객체에 Setter 함수 만들기

- `PostSend()` / `PostRecv()` 함수들 기준으로 `IOCPCore::IoThread()` 수정하기.