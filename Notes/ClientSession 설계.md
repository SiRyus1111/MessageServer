# ClientSession 설계

## ClientSession의 의미

> `ClientSession` 객체는 해당 클라이언트에 대한 정보와 동작을 모아놓은 객체입니다.

(`ClientSession` 계층에 속해서,
직접 송 / 수신 로직에 간섭하지 않고 `IPacketChannel`의 함수만 호출합니다.)

## ClientSession의 멤버 변수 / 함수

(멤버 변수)

- 매니저를 참조하기 위한 `weak_ptr`
  - 해당 변수는 메인 스레드가 초기화함
- 소켓을 감싼 객체
  - 해당 변수는 메인 스레드가 초기화함
- **한 스레드만 송신을 하게 하기 위한 `is_sending` 플래그**
- 송신 큐(`send_queue`)
- 송신 큐와 `is_sending`을 보호하기 위한 `std::mutex`
- 해당 세션의 종료 상황을 나타내는 `std::atomic` 변수
- 해당 세션의 닉네임을 나타내는 `std::string` 문자열
- 여러 스레드가 동시에 해당 클라이언트 세션의 상태를 바꿀 수 없게 하는 `std::mutex`
- 비동기 I/O 종료 통지를 위한 `pending` / `closing` / 비동기 I/O 함수를 원자적으로 실행할 수 있게 해주는 `io_lifecycle_mutex`
- 비동기 I/O 종료 통지를 위한 `io_lifecycle_cv`
- 비동기 I/O 전용 `OVERLAPPEDEx` 객체 `send_overlapped_ex` / `recv_overlapped_ex`

(락은 무조건 밖 -> 안으로 잠금.)

(멤버 함수)

- `ThreadPool`에서 해당 클라이언트로 송신한다는 의미의 추상화 함수 `SendPacket()`
- 한 스레드만 종료 절차를 수행할 수 있게 해주는 `TryToClose()`
- 각 클라이언트 별 예외 핸들러(`HandleException()`)
- 패킷을 생성하는 함수(`GeneratePacket()`)
- 패킷 핸들러(패킷을 `ITask`로 바꿔주는 함수)(`HandlePacket()`)
- 매니저에 등록하는 함수(`RegisterToManager()`)
- 비동기 I/O 종료 통지를 위한 설계에서 필요한
  - `FinishIoIfClosing()`
  - `PostSend()`
  - `PostRecv()`

`Recv()`는 `ClientSession`이 아닌 `IOCPCore`에서 해당 `ClientSession`의 `shared_ptr`을 가진 상태로 수행합니다.

왜 패킷을 생성하는 함수와 패킷 핸들러를 해당 객체 내부에 놓냐면,
해당 객체의 정보를 사용해서 `Packet`과 `ITask`를 생성하기 위함입니다.

### ClientSession과 Manager의 관계

`Manager`는 `shared_ptr`로 `ClientSession`의 수명을 보장해줍니다.
`Manager`는 `shared_ptr`로 각 `ClientSession`에 접근합니다.

`ClientSession`은 `Manager`를 통해 다른 `ClientSession`고 상호작용합니다.
`ClientSession`은 `weak_ptr`를 사용하여 순환 참조를 방지합니다.

### ClientSession의 수명 보장

`ClientSession`은 오직

- `Manager`

에서만 수명을 보장합니다.

다른 곳에서는 해당 `ClientSession`에 수명에 책임을 지지 않습니다.
(다른 곳에서는 `weak_ptr`를 사용하여 해당 객체에 접근합니다.)

왜 그렇냐면,
`ClientSession`을 직접적으로 관리하는 부분(`Manager`)이기 때문에
해당 객체에 수명이 보장되어야 하기 때문입니다.
(자세한건 `Manager` 설계 문서 참조)

애초에 `Manager`의 역할이 `ClientSession`의 수명 보장이기도 합니다.

`Manger`는 해당 `shared_ptr`를 제거해서
해당 `ClientSession`을 관리 목록에서 제거함으로써
해당 `ClientSession`을 물리적으로 메모리에서 해제합니다.

#### 수명 보장의 예외 사항

기본적으로는 `Manager`가 `ClientSession`의 수명을 보장하지만,
IOCP / Overlapped I/O를 도입하면 
해당 `ClientSession`이 `WSASend()` / `WSARecv()`를 수행하는 동안 파괴되디 않아야 합니다.

즉, `Manager` 뿐만 아니라 송 / 수신 스레드에서도 일시적으로 `shared_ptr`를 들고 있게 됩니다.
해당 `shared_ptr`은 해당 `ClientSession`에 대한 송 / 수신을 끝내는 것으로 소멸합니다.