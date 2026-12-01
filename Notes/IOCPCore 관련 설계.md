# `IOCPCore` 관련 설계

해당 서버 프로젝트에는 IOCP를 도입합니다.
더럽게 어렵습니다.

그래서 송 / 수신 스레드가 별도의 스레드 풀 유사 객체로 필요합니다.

일단 그 송 / 수신 스레드가 있을 객체를 해당 객체로 정합니다.

## 간단 요약

(Completion Key)

송수신의 결과로 해당 소켓을 소유한 `ClientSession`에 조작을 할 것이기 때문에
`ClientSession`을 Completion Key로 설정해서
소켓의 송 / 수신이 완료될 시 소켓에 대응하는 `ClientSession`을 찾을 수 있게 한다.
(`ClientSession`은 해당 소켓을 소유해야함, 다시 `WSASend()` / `WSARecv()`를 할 때 용)

(IOCP에 추가로 필요한 부가정보 저장하는 법)

`OVERLAPPED` 객체를 확장한 `OVERLAPPEDEx` 객체를 사용한다.

```cpp
struct OVERLAPPEDEx : public OVERLAPPED {
    uint32_t SR_check;
    WSABUF wsa_buf;
    std::vector<std::byte> buf;
    size_t done = 0; // 누적 송수신량
    std::shared_ptr<ClientSession> owner;
};
```

이러면 내부의 `overlapped` 객체의 주소를 사용해서
`WSASend()` / `WSARecv()` 함수를 호출한다면
`GQCS()`(`GetQueuedCompletionStatus()`) 함수를 호출했을 때
뒤의 여러 필드들이 그대로 반환(사실상 반환 아님?)되는 `overlapped` 뒤에 위치해서,
그걸 `OVERLAPPEDEx`로 읽으면 저 값들이 부활한다.

저 값들은,

- `SR_check` : Send인지 Recv인지 나타내는 정보
- `wsa_buf` : 실제 송신 대상인 `WSABUF`
- `std::vector<std::byte> buf` : `wsa_buf.buf`가 가리키고 있는 실제 송신 대상 버퍼
- `done` : 누적 송수신량
- `owner` : 송수신중 Completion Key인 `ClientSession`의 수명을 보장해주기 위한 스마트 포인터 참조

이런 역할로,
`WSARecv()` / `WSASend()`를 호출하는 곳과
`GQCS()`를 호출하는 곳이 달라도 정보를 그대로 이어서 볼 수 있게 해준다.

(스레드 구조)

- `accept` 스레드(메인 스레드)
  - 기본 세팅을 한다.
  - `accept()` 후 해당 소켓을 송수신 스레드와 공유하는 CP에 등록한다.
  - `WSARecv()`를 미리 불러놓는다.
- 송수신 스레드
  - `GQCS()`를 불러서 입출력의 결과를 받는다.
  - `overlapped`를 `OVERLAPPEDEx`로 읽어서 부가 정보들을 부활시킨다.
  - `OverlappedEx->SR_check`를 읽어서 입력의 결과인지 출력의 결과인지 확인한다.
    - 입력의 결과라면, 완료된 입력을 처리하는 로직을 수행한다.
    - 출력의 결과라면, 완료된 출력을 처리하는 로직을 수행한다.
      - 출력을 처리하고 나서 다시 `WSARecv()`를 다시 불러놓는다.
    - 만약 패킷의 일부만 송수신 됐을 경우, 
    `done`(전의 `GQCS()`가 호출됐던 시점까지의 총 송수신량)
    `wsa_buf.len`(이번 송수신함수 호출에서 보냈어야할 양)
    `buf`(실제 버퍼, 이 버퍼의 주소를 기반으로 `wsa_buf->buf`를 수정하면 됨.)
    (`GQCS()`가 별도로 반환한)`bytes`(이번 송수신에서 보낸 양)
    를 활용해서
    다시 `WSASend()` / `WSARecv()`를 처리한다.
- `WSASend()`
  - `WSASend()`는 외부 스레드에서 호출하는데,
  다른 `WSASend()` 함수가 송수신 중에 `WSASend()`를 호출하면 안되므로
  (중복 송수신 안됨)
  `WSASend()`를 잠그는 플래그 변수(`is_sending`)와 뮤텍스를 만들어놓고
  이미 `WSASend()`가 처리되고 있는 경우(`is_sending == true`)
  따로 파놓은 송신 큐에 넣게 하고,
  `WSASend()`로 인한 송수신 스레드의 송신 동작이 끝나기 전(`is_closing = false`로 설정)에
  송신 큐가 비어있나 확인해서 남은 패킷까지 송신해주면 된다.

## `ClientSession`과의 역할 분리

`ClientSession`도 송 / 수신 로직에 겹쳐있는만큼 두 객체의 역할 분리가 중요합니다.

`IOCPCore`에서는 직접적인 수신, 간접적인 송신을 담당합니다.

수신 과정은

1. `IOCPCore` / `ClientSession`을 생성하는 부분에서 `ClientSession`의 소켓에 대해서 `WSARecv()`를 호출
2. `IOCPCore`의 송수신 스레드에서 `GQCS()`를 호출해서 해당 `WSARecv()`의 결과를 받음
(하나의 버퍼에 헤더랑 페이로드를 둘 다 받음, 
충분히 송신이 안 되었으면 반복적으로 같은 버퍼에 오프셋을 이동시킨 채 계속 받음.)
3. `IOCPCore`의 송수신 스레드에서 받은 데이터로 패킷을 조립함(`memcpy()`로 복사)
4. `IOCPCore`의 송수신 스레드에서 `ClientSession::HandlePacket()`을 호출해 패킷을 `ITask`로 바꿈
5. `IOCPCore`의 송수신 스레드에서 `ITask`로 바꾼 패킷을 `ThreadPool::PushTask()`로 `Push()`함.
6. 다시 `WSARecv()`를 걸어놓음

송신 과정은

1. `ThreadPool::WorkerThread()`에서 `ClientSession::Send()`를 호출함
2. `ClientSession::Send()`에서 패킷을 `memcpy()`로 헤더->페이로드 순서로 버퍼에 담은 후 `ClientSession::is_sending`을 활성화하고 `ClientSession`의 소켓에 대해서 `WSASend()`를 호출함
(버퍼에 송신할 패킷을 담고 있기 때문에 해당 `Send()`를 떠나도 괜찮음)
(동시에 `WSASend()` 하면 안되므로 `is_sending` 플래그를 사용함)
3. 중간에 송신이 다 되지 않은 경우 `IOCPCore`의 송수신 스레드에서 
`OVERLAPPEDEx::done`(총 송신량)을 읽어서 남는 부분 송수신
4. 송신 중에 또 `ClientSession::Send()`가 불리면 `SendQueue`에 넣음.
그리고 완료 후에는 큐를 확인하고 비었을 때만 `is_sending` 플래그를 비활성화함

EX. `IOCPCore`의 송수신 스레드에서
전송이 잘 되지 않은 경우 별도의 `NetState` 객체에 해당 예외 상황을 담아
`ClientSession::HandleException()` 함수에 넣어서 예외 처리를 함.

즉, 직접적인 수신 / 간접적인 송신과 패킷 조립 자체는 `IOCPCore()`가 담당하지만,
중간에 필요한 유틸리티들은 Completion Key인 `ClientSession`의 코드를 사용합니다.
그리고 두 객체 사이의 통신은 후술할 `OVERLAPPEDEx` 객체가 담당합니다.

여기서 중요한 가정이 필요한데,
패킷의 헤더와 페이로드가 일자로 이어져있다는 가정이다..
이거 어떻게 구현하지

### `WSASend()` / `WSARecv()`를 호출하는 곳

`WSARecv()`는 

- `accept()` 직후나
- 송수신 스레드에서 모든 바이트가 수신되지 않았다고 판명되었을 때,(추가 수신 필요)
- 송수신 스레드에서 `WSARecv()` 처리 절차를 종료할 때(모든 바이트가 수신됨)
  - 다시 `WSARecv()` 해줘서 대기해줘야함

호출됩니다.

`WSASend()`는

- `ClientSession::Send()` 함수에서 대기가 없을 때나
- 송수신 스레드에서 모든 바이트가 수신되지 않았다고 판명되었을 때나
- 송수신 스레드에서 추가적으로 송신해야할 패킷이 있을 경우에

호출됩니다.

## Completion Key

Completion Key는 `ClientSession`입니다.
해당 Completion Key가 도중에 사라지지 않도록,
후술할 `OVERLAPPEDEx` 객체에 `shared_ptr<ClientSession>`을 담아서 수명을 보장해줍니다.

## `OVERLAPPEDEx`

`OVERLAPPEDEx` 객체는 `OVERLAPPED` 객체의 확장 객체입니다.

```cpp
// I/O의 어느 부분을 수행하고 있는지 나타내는 열거형
enum class IO_INFO {
    HEADER_RECV, // Recv는 해당 패킷의 길이가 헤더에 담겨있으므로 헤더 / 페이로드 따로 받음
    PAYLOAD_RECV,
    PACKET_SEND // Send는 이미 해당 패킷의 길이를 알 수 있으므로 한꺼번에 보냄
};

struct OVERLAPPEDEx : public OVERLAPPED {
    IO_INFO io_info;
    WSABUF wsa_buf;
    std::vector<std::byte> buffer;
    size_t done = 0; // 누적 송수신량
    std::shared_ptr<ClientSession> owner;
};
```

먼저, `WSASend()` / `WSARecv()` 하기 전에 해당 객체의 값을 세팅합니다.

예를 들어, `wsa_buf.buf = buffer`라던지,
`wsa_buf.len = sizeof(PacketHeader)`라던지..

그 다음에
`WSASend()` / `WSARecv()`를 호출하며
`OVERLAPPEDEx::wsa_buf`를 송수신할 버퍼에 넣고,
`OVERLAPPEDEx::overlapped`를 `OVERLAPPED`를 넣는 매개변수에 넣습니다.

이러면 `GQCS()`를 호출했을 때 `overlapped`의 주소부터 `OVERLAPPEDEx`로 확장해서 읽으면

- 송 / 수신한 데이터 정보(`buf`)
- 송 / 수신한 길이 정보(이건 별개의 변수로 해결)
- 누적 송 / 수신한 길이 정보(`done`)
- 송 / 수신할 길이 정보(`wsa_buf.len`)
- 송 / 수신중 뭘 하고있었는지(`SR_check`)

를 다 알 수 있습니다.

물론 조금 위험한 방식이긴 합니다..

### `OVERLAPPEDEx` 객체의 수명 관리

## `IOCPCore`의 멤버

(멤버 변수)

- CP객체 `ComPort`

(멤버 함수)

- 송 / 수신 스레드와 그 하위 함수들
- `const HANDLE&`로 CP 객체 핸들을 얻는 Getter 함수(해당 핸들은 수정되면 안되므로 상수 레퍼런스.)
  - 외부에서 `Comport`에 접근해야하는 부분(메인(`accept()`) 스레드의 `CreateIoCompletionPort()` 등)에서 사용
- `OVERLAPPEDEx`를 세팅해주는 함수(실수 방지)

## 송 / 수신 스레드의 설계

일단, `GQCS()` 함수로

- 송수신한 바이트 수(`bytes`)
- `OVERLAPPEDEx` 객체로 변환 가능한 `OVERLAPPED` 객체
- Completion Key인 `ClientSession*`

를 얻습니다.

그 후, `ClientSession*` 객체에서 해당 클라이언트 세션의 소켓을 얻습니다.
그리고, `OVERLAPPEDEx` 객체에서 `io_info`를 얻어 해당 I/O 작업이 어떤 종류의 I/O 작업인지를 기준으로 조건문을 돌립니다.

조건문 내부는 이렇습니다.
(`OVERLAPPEDEx` 객체를 세팅하는 부분은 다루지 않습니다.)
(헤더와 페이로드는 같은 버퍼를 사용합니다.)

```text
1. ex->io_info == HEADER_RECV
  1-1. 모든 바이트를 못 받은 경우
    - ex->io_info를 HEADER_RECV로 못 받은 부분부터 다시 WSARecv() 호출
  1-2. 모든 바이트를 받은 경우
    - ex->io_info를 PAYLOAD_RECV로 WSARecv() 호출

2. ex->io_info == PAYLOAD_RECV
  2-1. 모든 바이트를 못 받은 경우
    - ex->io_info를 PAYLOAD_RECV로 못 받은 부분부터 다시 WSARecv() 호출
  2-2. 모든 바이트를 맏은 경우
    - memcpy()로 패킷 조립
    - 패킷을 ITask로 변경
    - ITask를 ThreadPool에 Push()
    - 다시 ex->io_info를 HEADER_RECV로 WSARecv()를 호출

3. ex->io_info == PACKET_SEND
  2-1. 모든 바이트를 못 보낸 경우
    - ex->io_info를 PACKET_SEND로 못 보낸 부분부터 다시 WSASend() 호출
    - ClientSession::is_sending은 계속 true 유지
  2-2. 모든 바이트를 보낸 경우
    - SendQueue를 확인해서 패킷이 있을 경우 해당 패킷에 대해 WSASend() 호출
    - ClientSession::is_sending은 false로 되돌림
```