# `IOCPCore` 관련 설계

해당 서버 프로젝트에는 IOCP를 도입합니다.
더럽게 어렵습니다.

그래서 송 / 수신 스레드가 별도의 스레드 풀 유사 객체로 필요합니다.

일단 그 송 / 수신 스레드가 있을 객체를 해당 객체로 정합니다.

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
중간에 필요한 유틸리티들은 후에 설명할 `OVERLAPPEDEx::owner`에서 나온 `shared_ptr<ClientSession>`을 사용합니다.
그리고 두 객체 사이의 통신은 후술할 `OVERLAPPEDEx` 객체가 담당합니다.

여기서 중요한 가정이 필요한데,
패킷의 헤더와 페이로드가 일자로 이어져있다는 가정입니다..
그냥 Zero-Copy를 포기하고 `memcpy()`로 옮기겠습니다..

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

~~Completion Key는 `ClientSession`입니다.~~
~~해당 Completion Key가 도중에 사라지지 않도록,~~
~~후술할 `OVERLAPPEDEx` 객체에 `shared_ptr<ClientSession>`을 담아서 수명을 보장해줍니다.~~

Completion Key는 두지 않습니다. 소켓이 필요하다면,
후에 설명할 `OVERLAPPEDEx` 객체의 `shared_ptr<ClientSession>` `owner`에서 소켓을 얻습니다.

왜 이렇게 하냐면,
`ClientSession`의 수명을 `OVERLAPPEDEx` 객체에서만 관리하게 하기 위해서입니다.
별개의 Completion Key를 두면 `ClientSession`의 수명 관리가 복잡해집니다.

그리고, Completion Key로는 생 포인터를 들고 있을 수 밖에 없습니다.
그렇기 때문에, Completion Key에 대한 수명 문제가 발생할 수 있습니다.
`OVERLAPPEDEx`에 몰아넣는 방식은 이런 문제를 피할 수 있습니다.

## `OVERLAPPEDEx`

`OVERLAPPEDEx` 객체는 `OVERLAPPED` 객체의 확장 객체입니다.

```cpp
// I/O의 어느 부분을 수행하고 있는지 나타내는 열거형
enum class IO_INFO {
    HEADER_RECV, // Recv는 해당 패킷의 길이가 헤더에 담겨있으므로 헤더 / 페이로드 따로 받음
    PAYLOAD_RECV,
    PACKET_SEND // Send는 이미 해당 패킷의 길이를 알 수 있으므로 한꺼번에 보냄
};

struct OVERLAPPEDEx {
    OVERLAPPED overlapped;
    IO_INFO io_info; // 해당 IO가 무슨 종류의 IO인지
    WSABUF wsa_buf; // 실제 WSASend() / WSARecv()에 넣을 버퍼
    std::vector<std::byte> buffer; // wsa_buf.buf
    std::shared_ptr<ClientSession> owner; // 비동기 I/O 중 ClientSession의 원본 OVERLAPPEDEx 수명 보호용(순환 참조)
};
```

먼저, `WSASend()` / `WSARecv()` 하기 전에 해당 객체의 값을 세팅합니다.

예를 들어, `wsa_buf.buf = buffer`라던지,
`wsa_buf.len = sizeof(PacketHeader)`라던지..
**`io_info = IN_INFO::HEADER_RECV`**라던지..

그 다음에
`WSASend()` / `WSARecv()`를 호출하며
`OVERLAPPEDEx::wsa_buf`를 송수신할 버퍼에 넣고,
`OVERLAPPEDEx::overlapped`를 `OVERLAPPED`를 넣는 매개변수에 넣습니다.

이러면 `GQCS()`를 호출했을 때 `overlapped`의 주소부터 `OVERLAPPEDEx`로 확장해서 읽으면

- 송 / 수신한 데이터 정보(`buf` / `wsa_buf.buf`)
- 송 / 수신한 길이 정보(이건 별개의 변수로 해결)
- 송 / 수신할 길이 정보(`wsa_buf.len`)
- 어느 송 / 수신을 하고있었는지(`io_info`)
- 어떤 `ClientSession`에 대한 송 / 수신인지(`owner`)

를 다 알 수 있습니다.

물론 이렇게 구조체를 확장해서 읽는 방식이 조금 위험한 방식이긴 합니다..

### `OVERLAPPEDEx` 객체의 수명 관리

**(이 파트는 폐기되었습니다. 이 파트의 내용은 과거의 발상입니다.)**
**(현재는 [해당 문서](./OVERLAPPEDEx%20객체의%20생존%20설계.md)에서 이어서 `OVERLAPPEDEx` 객체의 수명에 대해 작성했습니다.)**

여기서 중요한건 이겁니다.

> 실행된 비동기 I/O에 대해 해당 I/O에 대한 명확한 완료 통지가 이루어지기 전까지는 `OVERLAPPEDEx` 객체는 소멸되면 안된다.

`OVERLAPPEDEx` 객체는 `ClientSession`보단 `IOCPCore` 쪽에서 수명을 보장해줘야 한다고 생각합니다.
`OVERLAPPEDEx` 객체는 `ClientSession`보단 비동기 I/O에 수명이 종속적인 구조체이기 때문입니다.

그래서 `IOCPCore` 쪽에서 수명을 보장해주되,
해당 객체의 소멸은 `ClientSession`이 트리거합니다.
(직접 소멸시킨다는건 아닙니다.)

기본적으로,
`IOCPCore`에서는 `OVERLAPPEDEx` 객체들을 `shared_ptr`의 형태로 들고 있습니다.

그리고 종료 함수(`ClientSession::TryToClose()`)가 호출되면,
해당 클라이언트가 소유하고 있는 소켓에 대해 `shutdown()`이 호출되어서,
`IOCPCore::IoThread`가 처리하고 있는 I/O도 종료됩니다.

만약 그런 종료 상황이 발생하게 되면,
어떤 분기를 통하든 해당 소켓의 모든 I/O가 종료되기 때문에,
`OVERLAPPEDEx` 객체도 삭제해버려도 되게 됩니다.

`IOCPCore::IoThread`의 해당 I/O 예외 처리 절차에서 해당 I/O를 담당하는 `OVERLAPPEDEx`를 종료시킨다면,
`OVERLAPPEDEx` 객체의 수명이 비동기 I/O에 종속적이게 됩니다.

그리고, 만약 `WSARecv()` / `WSASend()`가 호출되어있지 않은 상황이라면
`ClientSession::TryToClose()`에서 `shutdown()`보다 먼저
해당 소켓에 `WSARecv()` / `WSASend()`를 호출해서 강제로 오류를 받게함으로써
해당 `OVERLAPPEDEx` 객체를 소멸시킬 수 있습니다.

> 요약하면,
> `OVERLAPPEDEx` 객체는 `IOCPCore`가 별도로 소유한다.
> `ClientSession::TryToClose()`가 트리거되었을 때,
> 해당 소켓에 대한 `shutdown()`을 호출하게 되어서
> `IOCPCore::IoThread()`의 오류 처리 절차에서 해제된다.
> 만약 `WSASend()` / `WSARecv()`가 호출되어있지 않아서 객체가 해제되지 않을 경우를 대비해서
> `TryToClose()`에서 별도로 해당 함수들을 한번 더 호출해준다.

#### `IoThread`가 `OVERLAPPEDEx` 객체들을 어떻게 획득할 수 있을까?

`OVERLAPPEDEx` 객체는 처음 송/수신용 객체 하나씩 만들어지고 등록된 후,
계속 재사용되는 객체입니다.

그렇기 때문에 첫 등록만 잘 하면 됩니다.

`recv_overlapped_ex`는 첫 `WSARecv()`(`ClientSession` 생성 직후) 시점에 하면 됩니다.
`send_overlapped_ex`는 매번 `ClientSession::Send()`에서 같은 객체를 계속 등록합니다.

## `IOCPCore`의 멤버

(멤버 변수)

- CP객체 `ComPort`
- 스레드들의 정보를 담을 컨테이너 `threads`

(멤버 함수)

- 송 / 수신 스레드와 그 하위 함수들
- `const HANDLE&`로 CP 객체 핸들을 얻는 Getter 함수(해당 핸들은 수정되면 안되므로 상수 레퍼런스.)
  - 외부에서 `Comport`에 접근해야하는 부분(메인(`accept()`) 스레드의 `CreateIoCompletionPort()` 등)에서 사용
- `OVERLAPPEDEx`를 세팅해주는 함수(실수 방지)

## 송 / 수신 스레드(`IoThread()`)의 설계

일단, `GQCS()` 함수로

- 송수신한 바이트 수(`bytes`)
- `OVERLAPPEDEx` 객체로 변환 가능한 `OVERLAPPED` 객체
  - 여기엔 `shared_ptr<ClientSession>`이 들어있습니다.

를 얻습니다.

그 후, `OVERLAPPEDEx::owner` 객체에서 해당 클라이언트 세션의 소켓을 얻습니다.
그리고, `OVERLAPPEDEx` 객체에서 `io_info`를 얻어 해당 I/O 작업이 어떤 종류의 I/O 작업인지를 기준으로 조건문을 돌립니다.

조건문 내부는 이렇습니다.
(`OVERLAPPEDEx` 객체를 세팅하는 부분은 다루지 않습니다.)
(헤더와 페이로드는 같은 버퍼를 사용합니다.)
(송신과 수신은 다른 `OVERLAPPEDEx` 객체를 사용합니다.)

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
    - 더 이상 SendQueue에 송신할 패킷이 없을 때 ClientSession::is_sending을 false로 되돌림
```

아, 그리고 이게 `WSASend()` 부분에서
`SendQueue`에 `Push()` / `Pop()` 하는 부분과 `ClientSession::is_sending = true`하는 부분은 원자적으로 수행되어야 레이스가 발생하지 않습니다.

`is_sending == true`를 확인하는 부분과 `SendQueue`에 `Push()`하는 부분 사이에 다른 스레드가 `is_sending`을 `false`로 설정하게 되면
`is_sending`이 `false`인데 `SendQueue`에는 보낼 패킷이 남아있어
해당 패킷이 송신되지 않는 문제가 발생하기 때문입니다.

## `IOCPCore`의 종료 절차

이것도 솔직히 스레드 풀이랑 비슷하다고 생각합니다.
다른 점은, `CV`를 사용하지 않고 `CP`를 사용한다는 점이라고 할 수 있겠습니다.

필요한 동작은 다음과 같습니다.

- 생성된 스레드들을 모두 대기 해제시켜준다.
- 생성된 스레드들이 확인하도록 `closing` 플래그를 `true`로 설정해준다.
- 생성된 스레드들에 대해 모두 `join()` 해준다.

근데 이거 어떻게 해야할지 모르겠습니다.
노답임..

- 생성된 스레드 대기 해제 : 모든 소켓에 대해 `shutdown()`을 날리면 되지 않을까요?
- `closing` 플래그 설정 : 이게 문제입니다. 
여기서 또 뮤텍스를 사용하게 되면 그냥 싱글 스레드로 돌리는 것과 다를 바가 없어질 것 같습니다..
IOCP의 장점이 퇴색된다고나 할까?

## 예외 처리가 필요한 부분

전부 연결 종료하는 부분입니다.

1. `WSASend()` / `WSARecv()`호출 후
    - `WSASend()` / `WSARecv()`의 반환값이 `SOCKET_ERROR`
      - `WSAGetLastError() == WSA_IO_PENDING`이 아닌 경우라면 `WSASend()` / `WSARecv()` 자체 실패.
2. `GQCS()` 호출 후
    - 반환값이 `FALSE`라면 두 가지 중 하나
      - `OVERLAPPED*`이 객체를 가리키고 있으면 IOCP 자체 오류 / 타임아웃
      - `OVERLAPPED*`이 객체를 기리키고 있지 않으면 비정상 종료 / I/O 실패
3. 각 패킷 송수신 완료 후 처리 중
    - (송수신한 바이트)`bytes == 0`이면 상대가 연결 종료