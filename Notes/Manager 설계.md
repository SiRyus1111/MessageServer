# Manager 설계

`Manager` 객체는 `ClientSession`과 서버에서 필요한 각 기능들을 모아놓은 객체입니다.
`Server` 객체와는 다릅니다.

- `Manager` : 이름 그대로 서버에서 **집단으로 관리가 필요한 것**들을 모아놓은 객체.
  - `ClientSession` : 매니저를 매개로 각 클라이언트 세션이 통신하고,
  매니저를 기반으로 클라이언트 세션의 **집합**이 관리된다.
  - 추후의 `Room` 같은 경우도 매니저를 매개로 각 룸에 접근하게 되고,
  매니저를 기반으로 룸의 **집합**이 관리된다.
- `Server` : `Manager`의 범위에 속하지 않는 것들을 모아놓은 객체.
  - `SocketToAccept` : 매니저의 관리 범위에는 속하지 않는다.(집단이 아님)
  - `ThreadPool` : 매니저의 관리 범위에는 속하지 않는다.(집단이 아님)

## `Manager`의 역할

`Manager`는 여러 관리 대상을 서로 이어주는 역할을 하며,
`ITask::Execute()`가 여러 클라이언트 세션을 조작하는 징검다리가 되어준다.

그리고 제일 중요한 역할로,
**관리 대상들의 수명을 보장해주는 역할을 한다.**

어떤 관리 대상이든 오직 `Manager`만이 절대적으로 해당 관리 대상의 수명을 책임진다.
즉, `Manager`에서 해당 관리 대상을 관리 목록에서 뺀다는 것은
더 이상 해당 객체가 살아있을 수 없다는 의미이다.
(물론 외부의 `weak_ptr`로도 살아있을 수 있지만, 일시적이다.)

즉, `Manager`는 각 관리 대상 객체들의 생존을 보장하는
중요한 객체이다.

## `Manager`의 멤버

- `clients` : 클라이언트 목록
- (현재는 이것 정도만 필요하다.)

### `Manager`의 멤버 함수

- `RegisterSession()` : 입력받은 `shared_ptr<ClientSession>`을 `clients`에 등록
- (추후) `BroadcastPacket()` : 입력받은 패킷을 브로드캐스트함(패킷 타입을 고려하지 않고 일단 브로드캐스트)

## `ClientSession`의 `Manager` 등록

`ClientSession`은 생성 시,
`Manager`에 등록되어야합니다.

초기 상태는 

- `ClientSession::manager_wp` : 비어있음
- `Manager::clients[해당 클라이언트 세션 ID]` : 비어있음

이 상태입니다.

해당 과정은 `ClientSession`을 생성(`make_shared`로)하는 부분(생성자는 아님)에서 진행합니다.

- `ClientSession::RegisterToManagerAndGetWp()`로 매니저에 해당 클라이언트를 등록한다.
  - 해당 함수에서는 `Manager::RegisterSession()` 함수를 호출한다.
- 입력받은 `shared_ptr<Manager>`로 `manager_wp`를 초기화한다. 
