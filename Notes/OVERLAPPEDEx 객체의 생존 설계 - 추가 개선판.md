# OVERLAPPEDEx 객체의 생존 설계 - 추가 개선판

기존의 `OVERLAPPEDEx` 생존 설계에는 문제가 있었습니다.

바로 

- 직접 동적 할당을 했기 때문에 일일히 해제를 해주어야하고,
- 조금만 건드려도 레이스 / 데드락 / UAF가 되기 때문에 유지 보수가 어려워지는

문제들이었습니다.

사실,
`OVERLAPPEDEx` 객체의 수명을 보장하는 더 좋은 방법이 있었습니다.

먼저, 불변식을 박아놓고 가겠습니다.

> `OVERLAPPEDEx` 객체는 비동기 I/O가 끝났을 때만 삭제할 수 있고,
> 해당 `OVERLAPPEDEx` 객체가 삭제된 후 비동기 I/O가 더 이상 실행될 수 없다.

가정은 이렇습니다.

> 같은 I/O는 한 번에 하나만 실행된다. 송신 하나, 수신 하나.

## 세 번째 방법

요약하면,

1. 처음에는 `ClientSession`이 값으로 `OVERLAPPEDEx` 객체를 소유해서
`ClientSession` 객체의 수명과 `OVERLAPPEDEx` 객체의 수명을 묶어버리고,
2. 또 `ClientSession` 객체의 수명은 `OVERLAPPEDEx` 객체의 `owner` `shared_ptr`로 보장하며
I/O마다 `OVERLAPPEDEx`의 `owner` `shared_ptr`을 `shared_from_this()`로 새로 할당하고,
(순환 참조)
I/O가 끝날 때 마다 `OVERLAPPEDEx`의 `owner` `shared_ptr`를 `reset()`으로 해제하며
3. `closing == true`일 때 더 이상의 비동기 I/O를 진행하지 않는

방법입니다.

기존에는

> `reset()` 이후 어떻게 다시 `shared_ptr`를 할당하지?

라는 질문에 부딛혀 폐기된 아이디어였지만,
`PostRecv()` / `PostSend()` 함수들 덕분에 `shared_from_this()` 함수가 떠올라서 이 아이디어가 가능하게 됐습니다.

이 방법은 `OVERLAPPEDEx` 수명 연장의 주체를 비동기 I/O 그 자체로 만들어서
비동기 I/O가 종료되지 않는 한 `OVERLAPPEDEx` 객체가 소멸되지 않으며,
매번 `shared_from_this()`를 통한 소유권 확보와 `reset()`(`std::move()`)을 통한 소유권 해제를 해줌으로써
`reset()`(`std::move()`) + `closing == true`를 이용해서 비동기 I/O를 종료할 때 `ClientSession`에 대한 소유권을 놓아줄 수 있습니다.

이러면 기존 로직의 복잡성은 상당히 내려갑니다. 그냥 `reset()` / `shared_from_this()`만 해주고
매번 비동기 I/O 함수를 호출할 때마다 `closing` 검사를 해주면 됩니다.

`TryMarkClosing()`에서도 굳이 CV를 쓸 이유가 없어집니다.
물론 `closing` / `WSASend()` / `WSARecv()`에 대한 뮤텍스는 남아있어야 합니다.

`CancelIoEx()`는 락을 잡을 필요가 없습니다.

`closing` 변경(스레드 풀)과 `closing` 확인(I/O스레드)과 `WSAIo()`(I/O스레드)가 같은 락에 묶여 실행되지 않으면

- `closing` 확인 -> `closing` 변경 -> `CancelIoEx()` -> `WSARecv()`로 `WSARecv()`가 안 끝날 수 있음.

하지만, 

- `closing` 변경 -> `closing` 확인 -> `CancelIoEx()`
- 이미 `WSARecv()` 돌아가고 있음 -> `closing` 변경 -> `WSARecv()` 완료 -> `closing` 확인
- 이미 `WSARecv()` 돌아가고 있음 -> `closing` 변경 -> `CancelIoEx()` -> `WSARecv()` 취소 -> `closing` 확인

이렇게 되어서 `CancelIoEx()`와 `closing` 변경 사이에 다른 스레드가 접근해도 괜찮기 때문에
`CancelIoEx()`는 락을 잡을 필요가 없습니다.

### UAF 문제(실제로 문제 없었음)

기존에는

1. 종료(스레드 풀) 스레드의 TryToClose() 진입
2. 종료 스레드의 io_lifecycle_mutex 획득
3. 종료 스레그의 closing = true
4. 종료 스레드의 뮤텍스 해제
5. I/O 스레드의 모든 I/O 완료 및 owner 해제
6. 종료 스레드의 Manager의 shared_ptr 해제
7. ClientSession 소멸
8. 종료 스레드의 `CancelIoEx((HANDLE)sock, nullptr)` / `closesocket(sock)` -> **UAF**

이렇게 `CancelIoEx()` / `closesocket()`이
해당 `ClientSession` 객체의 소멸 후 실행될 수 있는 문제가 발생할 수 있었습니다.

그렇기 때문에,
`TryToClose()` 함수에서도 자기 자신의 `shared_ptr`을 소유하고,
함수 반환 시 해당 `shared_ptr`가 삭제되도록 합니다.

> 앞의 내용은 해당 `ClientSession`에 접근하는 `CloseClientTask`(가칭)가
> `shared_ptr`를 들고 접근하므로
> **실제로는 UAF 문제가 없습니다.**
> 그러므로 `TryToClose()` 함수는 자기 자신의 `shared_ptr`을 소유하지 않습니다.