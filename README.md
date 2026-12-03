# STM32F429 TouchGFX 차량 대시보드

STM32F429I-DISCO 보드와 TouchGFX로 구현한 차량용 디지털 대시보드 데모입니다. 가변저항과 조도 센서의 ADC 값을 FreeRTOS 태스크에서 처리하고, 속도·RPM·주변광·헤드라이트·방향지시등·비상등 상태를 320 × 240 터치 화면에 실시간으로 표시합니다. 이벤트 플래그와 독립형 워치독(IWDG)을 이용해 주요 태스크의 동작 상태도 감시합니다.

## 주요 기능

- 가변저항 입력을 `0~180 km/h` 속도와 `0~100%` RPM으로 변환
- 속도에 따른 게이지 색상 변경 및 히스테리시스가 적용된 과속 경고
- 조도 센서 기반 자동 헤드라이트와 `AUTO → ON → OFF` 수동 모드 전환
- 좌·우 방향지시등의 상호 배타적 제어, 500ms 간격 점멸, 5초 자동 해제
- 좌·우 램프를 동시에 점멸하는 비상등 제어
- 필터를 거친 센서 ADC 값(0~4095)을 확인하는 별도의 모니터 화면
- ADC DMA, 메시지 큐, 세마포어, 뮤텍스, 소프트웨어 타이머를 활용한 FreeRTOS 기반 처리
- `SensorTask`, `ControlTask`, `WarningTask` 상태 감시 및 IWDG 기반 재시작
- 큐 기반 USART1 로그와 보드 LED 생존 신호 제공
- 실제 보드와 TouchGFX 시뮬레이터 모두 지원

## 하드웨어 구성

| 구분 | 핀 | 용도 |
| --- | --- | --- |
| MCU | STM32F429ZITx | Cortex-M4F, LQFP144 |
| 디스플레이 | 보드 내장 LCD | 320 × 240, RGB565(16bpp), 터치 입력 |
| 조도 센서 | PA5 / ADC1_IN5 | 주변광 측정 |
| 가변저항 | PC4 / ADC1_IN14 | 속도 및 RPM 입력 |
| 헤드라이트 출력 | PG2 | 실제 점등 상태 출력 |
| 좌측 방향지시등 | PG3 | 좌측 점멸 출력 |
| 우측 방향지시등 | PG9 | 우측 점멸 출력 |
| 상태 LED | PG14 / LD4 | 500ms마다 토글되는 시스템 생존 신호 |
| 디버그 UART | USART1 | 115200-8-N-1 로그 출력 |

ADC1은 두 채널을 스캔하고 DMA2 Stream 0으로 값을 전달합니다. 센서 값은 20ms마다 샘플링하며 1/8 비율의 저역 통과 필터를 적용해 화면의 흔들림을 줄입니다.

## 화면 조작

대시보드 상단은 세 개의 터치 영역으로 나뉘며, 화면 중앙 하단에는 비상등 영역이 있습니다.

| 터치 영역 | 동작 |
| --- | --- |
| 상단 왼쪽 | 좌측 방향지시등 켜기/끄기 |
| 상단 가운데 | 헤드라이트 모드 순환 (`AUTO → ON → OFF`) |
| 상단 오른쪽 | 우측 방향지시등 켜기/끄기 |
| 중앙 하단 `HAZARD` | 비상등 켜기/끄기 |
| 하단 정보 영역 | 센서 모니터 화면으로 이동 |
| 센서 모니터 화면 전체 | 대시보드로 돌아가기 |

자동 헤드라이트에는 히스테리시스를 적용했습니다. 조도 ADC 값이 3200보다 낮으면 켜지고, 3400보다 높아지면 꺼져 경계값 부근에서 출력이 빠르게 반복 전환되는 현상을 방지합니다.

좌·우 방향지시등은 켠 뒤 5초가 지나면 일회성 소프트웨어 타이머가 자동으로 해제합니다. 자동 해제 직전에 반대쪽(또는 같은 쪽)을 다시 켜면, 이전 타이머가 이미 보낸 해제 명령이 새로 켠 지시등을 끄지 않도록 타이머를 마지막으로 시작한 뒤 5초가 지나지 않은 해제 명령은 무시하고 `Stale turn cancel ignored` 로그를 남깁니다. 비상등은 자동 해제되지 않으며, 비상등이 켜진 동안에는 좌·우 방향지시등 명령을 무시합니다. 과속 경고는 `130 km/h` 이상에서 켜지고 속도가 `120 km/h` 이하로 내려가면 꺼집니다. 속도 게이지는 `90 km/h` 이하에서 청록색, 그 위에서 주황색이며, 과속 경고가 켜져 있는 동안에는 경고와 같은 기준으로 빨간색을 유지합니다. TouchGFX 시뮬레이터도 같은 과속 기준을 사용합니다.

## 소프트웨어 구조

| 태스크 | 우선순위 | 역할 |
| --- | --- | --- |
| `HealthTask` | High | 주요 태스크의 이벤트 플래그를 1초 단위로 확인하고 정상일 때만 IWDG를 갱신 |
| `ControlTask` | AboveNormal | 센서와 터치 명령을 처리하고 헤드라이트·방향지시등 GPIO 상태 계산 |
| `SensorTask` | Normal | ADC DMA 완료를 기다린 뒤 입력값 필터링 및 속도·RPM 변환 |
| `WarningTask` | Normal | 과속 히스테리시스를 적용하고 최종 GUI 상태 생성 |
| `GUI_Task` | Normal | TouchGFX MVP 모델의 최신 상태를 화면에 반영 |
| `defaultTask` | Normal | LD4 생존 LED 토글 |
| `LoggerTask` | Low | ADC 오류, 과속 상태 변경, 태스크 누락, 5초 주기 조도 통계와 태스크별 스택 여유량을 USART1로 출력 |

센서·경고·GUI 상태 큐는 길이 1의 최신값 큐로 운용해 오래된 데이터가 누적되지 않게 합니다. GUI 명령은 길이 16의 별도 큐로 전달되며, TouchGFX 모델은 큐가 일시적으로 가득 찬 경우 최대 8개의 명령을 로컬에 보관했다가 다시 전송합니다. ADC 완료는 바이너리 세마포어로 알리고, 조도 통계는 뮤텍스로 보호하며, 방향지시등 자동 해제에는 일회성 소프트웨어 타이머를 사용합니다.

## 상태 감시와 재시작

`SensorTask`, `ControlTask`, `WarningTask`는 정상 처리 시 각자의 이벤트 플래그를 설정합니다. `HealthTask`는 세 플래그가 모두 확인된 경우에만 IWDG를 갱신하고, 누락된 플래그가 있으면 비트 마스크를 USART1에 기록합니다. IWDG는 32kHz LSI, 64분주, reload 2499 설정으로 약 5초의 제한시간을 사용하므로 주요 처리 흐름이 멈추면 MCU가 자동으로 재시작됩니다. 감시 대상은 센서 처리, 차량 제어, 경고 판단 세 흐름입니다. 화면 갱신과 터치 입력을 맡는 `GUI_Task`, 로그 출력을 맡는 `LoggerTask`는 감시하지 않으므로 이 둘이 멈추면 재시작되지 않고, 차량 제어 출력은 계속 동작합니다. 디버거 중단점에서 멈춘 동안에는 IWDG도 함께 멈추도록 설정해 디버깅 중에 재시작되지 않습니다.

FreeRTOS의 동적 메모리 할당 실패와 태스크 스택 오버플로 훅도 `Error_Handler()`로 연결되어 있습니다. `Error_Handler()`는 인터럽트를 끄고 멈추므로 IWDG 제한시간이 지나면 MCU가 재시작됩니다.

부팅 시 `[boot] reset cause = ...` 로그로 직전 리셋 원인(IWDG, power-on, NRST pin 등)을 출력하므로 워치독에 의한 재시작인지 확인할 수 있습니다. 또한 `LoggerTask`가 5초마다 `[stack] free bytes ...` 로그로 각 태스크의 스택 최저 여유량을 출력합니다.

고장 주입 시험은 `main.c`의 `APP_HEALTH_TEST_DROP_MASK`에 끊을 태스크의 비트(`APP_HEALTH_SENSOR_BIT`, `APP_HEALTH_CONTROL_BIT`, `APP_HEALTH_WARNING_BIT`)를 넣어 빌드합니다. 해당 태스크 신호가 빠지면 `HealthTask`가 IWDG를 갱신하지 않아 약 5초 뒤 MCU가 재시작됩니다. 평소에는 `0U`로 둡니다.

## PC 동작 비교 시험

보드 없이 리팩터링 전후 `main.c`의 태스크 동작이 같은지, 그리고 의도한 동작 변경(늦은 방향지시등 해제 명령 무시)이 그 경우에만 차이를 내는지 PC에서 비교하는 시험이 `Tests/equivalence/`에 있습니다. 실행 방법과 한계는 [Tests/equivalence/README.md](Tests/equivalence/README.md)를 참고합니다.

```powershell
python Tests/equivalence/run_equivalence.py --seeds 200 --mutants
```

## 개발 환경

- STM32CubeIDE
- STM32Cube FW_F4 V1.28.3
- TouchGFX 4.22.1
- FreeRTOS / CMSIS-RTOS v2
- STM32CubeProgrammer(보드 다운로드 시 필요)

## 빌드 및 실행

### STM32CubeIDE

1. 저장소를 클론합니다.
2. STM32CubeIDE에서 `File > Import > Existing Projects into Workspace`를 선택합니다.
3. `STM32CubeIDE` 디렉터리를 프로젝트 경로로 지정합니다.
4. 프로젝트를 빌드한 뒤 STM32F429I-DISCO 보드에 다운로드합니다.

### TouchGFX 시뮬레이터

1. `TouchGFX/01_PoolDemo_f429ic.touchgfx`를 TouchGFX Designer로 엽니다.
2. `Run Simulator`를 실행합니다.

시뮬레이터에서는 기본 센서값으로 화면이 시작되며, 터치 영역을 이용해 헤드라이트 모드, 방향지시등, 비상등 동작을 확인할 수 있습니다. 보드 전용 ADC, GPIO, IWDG 동작은 시뮬레이터에 포함되지 않습니다.

## 주요 디렉터리

```text
Core/                 STM32 초기화 코드와 FreeRTOS 애플리케이션 로직
Drivers/              STM32 HAL, CMSIS, 보드 지원 드라이버
Middlewares/          FreeRTOS와 TouchGFX 미들웨어
STM32CubeIDE/         STM32CubeIDE 프로젝트 및 링커 스크립트
TouchGFX/gui/         직접 작성하는 MVP 화면·모델 코드
TouchGFX/generated/   TouchGFX Designer 자동 생성 코드
TouchGFX/target/      보드별 TouchGFX HAL 및 터치 드라이버
```

`TouchGFX/generated` 아래의 파일은 TouchGFX Designer가 다시 생성하므로 직접 수정하지 않는 것을 권장합니다.
