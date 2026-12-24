# TODO

- 각 객체의 스코프에 따라 접근하는 방법 생각해보기.
- 패킷의 정당성 검사는 언제 하지?
- 송 / 수신 버퍼를 `shared_ptr`로 복사하지 않고 설정할 수는 없을까?
- `PacketHeader` 객체에 Setter 함수 만들기

## 송수신부

- `SendQueue` / `is_sending` 적용하기
- `IoThread` 예외처리하기
- `ClientSession`의 `GeneratePacket()` / `HandlePacket()` 함수 작성하기