# STM32F429 TouchGFX 차량 대시보드

STM32F429I-DISCO 보드와 TouchGFX로 구현한 차량용 디지털 대시보드 데모입니다. 가변저항과 조도 센서의 ADC 값을 FreeRTOS 태스크에서 처리하고, 속도·RPM·주변광·헤드라이트·방향지시등 상태를 320 × 240 터치 화면에 실시간으로 표시합니다.

## 주요 기능

- 가변저항 입력을 `0~180 km/h` 속도와 `0~100%` RPM으로 변환
- 속도에 따른 게이지 색상 변경 및 `130 km/h` 초과 시 과속 경고 표시
- 조도 센서 기반 자동 헤드라이트와 `AUTO → ON → OFF` 수동 모드 전환
- 좌·우 방향지시등의 상호 배타적 제어와 500ms 주기 점멸
- 센서 원시값을 확인할 수 있는 별도의 모니터 화면
- ADC DMA, 메시지 큐, 세마포어, 뮤텍스를 활용한 FreeRTOS 기반 처리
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

ADC1은 두 채널을 스캔하고 DMA2 Stream 0으로 값을 전달합니다. 센서 값은 20ms마다 샘플링하며 간단한 저역 통과 필터를 적용해 화면의 흔들림을 줄입니다.

## 화면 조작

대시보드 상단은 세 개의 터치 영역으로 나뉩니다.

| 터치 영역 | 동작 |
| --- | --- |
| 상단 왼쪽 | 좌측 방향지시등 켜기/끄기 |
| 상단 가운데 | 헤드라이트 모드 순환 (`AUTO → ON → OFF`) |
| 상단 오른쪽 | 우측 방향지시등 켜기/끄기 |
| 하단 정보 영역 | 센서 모니터 화면으로 이동 |
| 센서 모니터 화면 전체 | 대시보드로 돌아가기 |

자동 헤드라이트에는 히스테리시스를 적용했습니다. 조도 ADC 값이 3250보다 낮으면 켜지고, 3500보다 높아지면 꺼져 경계값 부근에서 출력이 빠르게 반복 전환되는 현상을 방지합니다.

## 소프트웨어 구조

- `SensorTask`: ADC DMA 완료를 기다린 뒤 조도와 가변저항 값을 필터링하고 최신 센서 데이터를 큐에 전달합니다.
- `ControlTask`: 터치 명령과 센서 데이터를 받아 헤드라이트·방향지시등·차량 상태를 계산하고 GPIO와 GUI 상태 큐를 갱신합니다.
- `TouchGFX_Task`: MVP(Model-View-Presenter) 구조로 최신 상태를 읽어 화면에 반영합니다.
- `LoggerTask`: ADC 오류와 5초 주기의 조도 통계를 USART1로 출력합니다.

보드와 GUI 사이에는 길이 1의 최신값 큐를 사용해 오래된 센서·상태 데이터가 누적되지 않도록 했습니다. 사용자 명령은 별도의 명령 큐로 전달되어 GUI와 제어 로직의 결합도를 낮춥니다.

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

시뮬레이터에서는 기본 센서값으로 화면이 시작되며, 터치 영역을 이용해 헤드라이트 모드와 방향지시등 동작을 확인할 수 있습니다.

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
