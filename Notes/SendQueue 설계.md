# SendQueue 설계

이전의 블로킹 소켓 + Thread-per-Client 채팅 서버의 `SendQueue`와는 다른 `SendQueue`입니다.

각 클라이언트마다 존재하며,
송신할 패킷이 저장된다는 점은 같지만,
그 외에는 다 다릅니다.

## 핵심

> `SendQueue`는 한 번에 한 개의 송신만 가능하게 하기 위해서,
> 한 개의 패킷이 송신 중일 때 송신 대기중인 패킷을 보관할 큐입니다.

## 그냥 큐를 `ClientSession`에 사용

말 그대로, 별도의 `SendQueue` 클래스를 만드는 것이 아닌,
그냥 `std::queue`를 `ClientSession`의 멤버로 둡니다.

왜냐하면, 해당 `ClientSession`객체 외부에서
`is_sending` 확인과 `send_mutex` 사용, 
`SendQueue`에서 `Push()` / `Pop()`하는 경우가 많기 때문입니다.

해당 큐의 동작은 `ClientSession`내의 별도의 함수로 둡니다.

## `SendQueue`의 용도

`SendQueue`는 아직 `WSASend()`로 인한 송신이 진행중일 때,
다른 송신할 패킷을 담아놓기 위한 큐입니다.

`WSASend()` 완료 후, 큐가 비어있는걸 확인하고,
비어있지 않으면 해당 스레드가 `SendQueue`의 패킷들까지 송신해줍니다.

말 그대로, `WSASend()`를 호출한 다른 스레드들이 계속 대기하지 않고 그냥 `SendQueue`에 `Push()`만 하고 다른 일을 할 수 있도록 하기 위한 큐입니다.

이 큐는 
빈 큐일 때 다른 스레드가 `Push()`하는걸 기다리는게 아닌
빈 큐일 때는 바로 스킵하고
다른 스레드가 전에 `Push()` 했으면 그것까지 처리해야하기 때문에
CV를 사용하지 않습니다.

## `ClientSession`의 `SendQueue`와 연관된 변수들

- `is_sending` : 이미 다른 송수신이 진행되고있는지를 나타내는 플래그입니다.
  - 해당 변수가 `false`라면 해당 플래그를 `true`로 변경한 후 그대로 `WSASend()`를 호출하지만,
  해당 변수가 `true`라면 해당 `SendQueue`에 `Push()`후 다른 일을 하러 갑니다.
  - I/O 스레드에서는 해당 변수를 변경합니다.
- `send_mutex` : `is_sending` / `send_queue`를 보호해주는 뮤텍스입니다.

## `SendQueue`와 `send_mutex` / `is_sending`의 동작

1. `send_mutex`를 얻습니다.
2. `is_sending`를 확인합니다.
    - `is_sending == false`라면 `is_sending = true`로 바꿔놓고 `WSASend()`를 호출합니다.(`send_mutex`는 해제합니다.)
      - 송신 완료 시, `send_mutex`를 잡고 `send_queue`가 비어있는지 확인하고
        - 비어있다면 `is_sending = false`로 바꿔놓고 다음 I/O를 처리합니다.
        - 비어있지 않다면 `send_queue`에서 해당 패킷을 `Pop()`하고 `is_sending`을 유지한 채 해당 패킷까지 송신합니다.
    - `is_sending == true`라면 `send_queue`에 `Push()` 하고 다른 일을 하러 갑니다.(`send_mutex`도 해제합니다.)

## `is_sending`을 어떤 패킷을 보냈는지 확인하지 않고 송신 패킷이면 변경해도 되는 이유

`send_mutex`와 `is_sending`의 조합으로
한 `ClientSession` 당 해당 `ClientSession`에서 `WSASend()`가 진행되는 스레드는 오직 하나 뿐입니다.

그렇기 때문에 `해당 클라이언트 세션에서 송신 완료된 스레드 == 해당 클라이언트 세션에서 송신 작업을 완료한 단 하나의 스레드`이므로
그냥 송신 완료된 스레드에서 바로 `is_sending`을 바꿔주면 됩니다.

## 편의성을 위한 선택

`send_queue`는 편의성을 위해
`std::vector<std::byte>`를 저장합니다.
`Packet` 구조체가 아닙니다.

송신 호출부(`ClientSession::SendPacket()`)에서 `send_queue`에 바로 `std::vector`로 변경해서 넣으면,
실제 송신부에서는 바로 해당 바이트열을 송신하면 됩니다.
굳이 번거로운 패킷 -> 바이트열(`std::vector`) 변경 절차를 거칠 필요가 없습니다.

즉, 패킷의 바이트열 변경 절차는 `ClientSession::Send()`에서 담당합니다.
