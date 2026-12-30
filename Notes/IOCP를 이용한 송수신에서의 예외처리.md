# IOCP를 이용한 송수신에서의 예외처리

이것도 중요합니다.
예외 처리는 정말 중요하죠.

> 중요한 것 : 모든 예외 상황에는 최대한 자세히 로그를 적습니다.

> 중요한 것 : 송수신부만 테스트하기 위해 임시로 `ThreadPool` 대신 `IOCPCore` 쪽에서 `ClientSession::TryToClose()` / `ClientSession::SendPacket()`를 호출합니다. 그래도 되겠지..?

- `GQCS()`
  - `FALSE` 반환 시
    - `overlapped == nullptr`인 경우
    - `overlapped != nullptr`인 경우
- 헤더 수신 시
  - 상대가 0바이트 보낸 경우
  - `PostRecv()`가 실패(`false`)한 경우
    - `closing == true`인 경우
    - `WSARecv()` 실패한 경우
  - 헤더의 `length` 필드의 값이 한계치를 넘은 경우
  - 페이로드 길이가 0인 경우
- 페이로드 수신 시
  - 상대가 0바이트 보낸 경우
  - `PostRecv()`가 실패(`false`)한 경우
    - `closing == true`인 경우
    - `WSARecv()` 실패한 경우
- 패킷 송신 시
  - 1바이트 이상의 바이트를 송신하려 했는데 0바이트만 송신된 경우
  - `PostSend()`가 실패한 경우
    - `closing == true`인 경우
    - `WSASend()`가 실패한 경우
- 유효한 `IO_INFO`가 아닌 경우

## `GQCS()`

### `FALSE` 반환 시

`GQCS()` 함수가 `FALSE`를 반환하는 경우는 결국

1. `overlapped == nullptr`인 경우
    - IOCP 자체의 문제.
2. `overlapped != nullptr`인 경우
    - I/O 자체가 실패한 경우

이렇게 나뉩니다.

#### `overlapped == nullptr`인 경우

> 여기서는 IOCP 자체의 문제임.

딱히 할게 없다..

그냥 로그만 출력해주고
스레드 풀에 `CloseClientTask`(가칭)를 만들어서 `PushTask()` 하고 `continue`..

#### `overlapped != nullptr`인 경우

> 여기서는 I/O 자체가 실패한 경우가 나옴.

일단 여기서는 `overlapped`가 `nullptr`가 아니기 때문에 `OVERLAPPEDEx` 객체를 만들 수 있습니다.
그래서 `OVERLAPPEDEx::owner::reset()`을 호출할 수 있기 때문에 `shared_ptr`를 무효화해서 순환 참조를 끊기 위해서 `reset()`을 호출해줍니다.

그리고 I/O 자체가 실패한 상황이므로 `WSAGetLastError()`를 호출해서 에러 코드를 뽑아 출력해줍니다.

그리고 종료해야하는 상황이기에 스레드 풀에 `CloseClientTask`(가칭)를 만들어서 `PushTask()` 하고 `continue`합니다.

## 헤더 수신 시

### 상대가 0바이트 보낸 경우

정상적인 연결 종료입니다.

`OVERLAPPEDEx::owner::reset()`을 호출한 후 스레드 풀에 `CloseClientTask`(가칭)를 만들어서 `PushTask()` 하고 `continue`합니다.

### `PostRecv()`가 실패한 경우

`PostRecv()`는 총 두 가지 원인으로 실패할 수 있습니다.

- `closing == true`를 감지한 경우
- `WSARecv()`가 실패한 경우

두 경우 모두 `OVERLAPPEDEx` 포인터는 `reset()` 되어있습니다.

두 경우에 대한 처리는 하나의 `if`문에서 처리합니다.
그래서 호환성이 중요합니다.

#### `closing == true`인 경우

다른 스레드에서 `TryToClose()` 함수를 실행한 경우입니다.
이미 `reset()` 되어있기 때문에 따로 `reset()`을 호출할 필요가 없습니다.

호환성을 위해, 다시 `CloseClientTask`(가칭)를 만들어서 `PushTask()`하고 `continue`합니다.
다시 `ClientSession::TryToClose()`가 호출되어도, CAS 로직으로 한 번만 종료 로직이 실행되기에 문제는 없습니다.

#### `WSARecv()`가 실패한 경우

`closing` 검사에는 걸리지 않았지만,
`WSARecv()` 자체가 실패한 경우입니다.

이 경우에는 다른 스레드에서 `TryToClose()`가 실행되지 않았다는게 보장이 되기 때문에,
`CloseClientTask`(가칭)를 만들어서 `PushTask()`하고 `continue` 하면 됩니다.

### 헤더의 `length` 필드의 값이 한계치를 넘은 경우

### 페이로드 길이가 0인 경우

페이로드 길이가 0인 패킷도 정상 패킷으로 취급합니다.
바로 `shared_ptr<Packet>`을 만들고 `shared_ptr<ITask>`를 만들어서 스레드 풀에 `PushTask()` 합니다.

## 페이로드 수신 시

### 상대가 0바이트 보낸 경우

### `PostRecv()`가 실패한 경우

#### `closing == true`인 경우

#### `WSARecv()`가 실패한 경우

## 패킷 송신 시

### 1바이트 이상의 패킷을 송신하려 했는데 0바이트가 송신된 경우

### `PostSend()`가 실패한 경우

#### `closing == true`인 경우

#### `WSASend()`가 실패한 경우

## 유효한 `IO_INFO`가 아닌 경우