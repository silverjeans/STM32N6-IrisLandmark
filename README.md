# STM32N6 Iris Landmark - 동공 추적 시스템

MediaPipe Iris Landmark 모델을 STM32N6570-DK 보드의 NPU에서 실시간으로 실행하여 동공(홍채) 중심 좌표를 추적하는 프로젝트입니다.

## 시스템 구성

```
카메라 (DCMIPP 192x192 캡처)
  → 중앙 60% 크롭 (115x115)
  → bilinear 리사이즈 (64x64)
  → /255.0 정규화 (float32)
  → NPU 추론 (Neural-ART, EC+SW 혼합)
  → 홍채 중심 좌표 출력
  → LCD 십자선 + UART 전송
```

## 하드웨어

| 항목 | 사양 |
|------|------|
| 보드 | STM32N6570-DK (Discovery Kit) |
| MCU | STM32N657X0, Cortex-M55 @ 800MHz |
| NPU | Neural-ART Accelerator @ 1GHz, 600 GOPS |
| 카메라 | 보드 내장 카메라 (MB1854B) |
| 디스플레이 | 800x480 LCD |

## AI 모델

| 항목 | 값 |
|------|-----|
| 원본 모델 | MediaPipe Iris Landmark (Google) |
| 입력 | 64x64x3 float32 [0..1] |
| 출력 1 | [1, 213] float32 - 71개 눈/눈썹 랜드마크 (x,y,z) |
| 출력 2 | [1, 15] float32 - 5개 홍채 포인트 (x,y,z) |
| 양자화 | int8 QDQ (ONNX Runtime, GI4E 데이터셋 2,472장 calibration) |
| 양자화 오차 | 0.46px (0.7%) vs float32 원본 |
| 추론 시간 | 42ms (약 24fps) |

## 개발 환경

| 도구 | 버전 |
|------|------|
| STM32CubeIDE | 1.14.0 |
| ST Edge AI | 4.0 |
| STM32CubeProgrammer | 2.18.0 |
| ONNX Runtime | 1.24.4 (WSL2, 양자화용) |

## 프로젝트 구조

```
IrisLandmark-STM32N6/
├── Application/STM32N6570-DK/
│   ├── Inc/
│   │   └── app_config.h          # Iris 모델 설정, 크롭 비율
│   ├── Src/
│   │   ├── main.c                # 메인 로직 (크롭, 추론, 칼만 필터, 디스플레이)
│   │   └── app_camerapipeline.c  # DCMIPP 카메라 파이프라인 (192x192)
│   └── STM32CubeIDE/             # CubeIDE 프로젝트 파일
├── Model/
│   ├── STM32N6570-DK/            # stedgeai 생성 NPU 코드
│   └── iris_landmark_64x64_int8.onnx  # 양자화된 모델
├── Middlewares/
│   ├── stedgeai-lib/              # ST Edge AI 런타임 라이브러리
│   └── ai-postprocessing-wrapper/ # 후처리 래퍼
└── STM32Cube_FW_N6/              # HAL 드라이버, BSP
```

## 빌드 및 배포

### 1. 외부 플래시 프로그래밍 (모델 데이터)
```
STM32CubeProgrammer:
- External Loader: MX66UW1G45G_STM32N6570-DK.stldr
- 파일: Model/STM32N6570-DK/network_data.hex
- 주소: 0x70380000
```

### 2. 펌웨어 빌드 및 실행
```
STM32CubeIDE:
- File → Import → Existing Projects into Workspace
- Root: Application/STM32N6570-DK/STM32CubeIDE
- Project → Clean → Build
- Run
```

### 3. 시리얼 모니터
```
COM4, 115200bps, 8N1
출력: IRIS: cx=40.09 cy=34.62 nx=0.526 ny=0.476 inf=42ms
```

## 주요 기술

- **int8 양자화**: ONNX Runtime으로 float32→int8 변환, GI4E 눈 이미지로 calibration
- **ST Edge AI**: stedgeai v4.0으로 NPU 코드 생성 (Conv→HW, PReLU→SW)
- **중앙 크롭**: 192x192 캡처 → 중앙 60% 크롭 → 64x64 (눈 클로즈업 효과)
- **칼만 필터**: 위치+속도 상태 추정으로 jitter 감소 + 빠른 반응
- **bilinear 리사이즈**: 부드러운 입력 생성으로 추론 품질 향상

## 활용 분야

디지털 리프랙터(검안기)에서 동공 추적:
- 측정 렌즈의 시축 정렬
- 동공 크기 측정
- 눈 깜빡임 감지
- 시선 방향 추정
- 자동 측정 트리거
