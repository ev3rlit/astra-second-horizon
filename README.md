# Astra — The Second Horizon

![산 그림자와 안개 사이를 가로질러 지평선 너머로 이어지는 거대한 구조물](docs/causeway.jpg)

물 위로 돌 하나가 떠오른다. 카메라가 산맥을 지나 구름 위로 올라가면, 처음에 보였던 거대한 건축물이 어디에 속해 있는지 비로소 드러난다.

**96초 · 2592 × 1080 · 2.40∶1 · 24 fps · 48 kHz 스테레오**

이 저장소에는 3D 세계를 생성하는 C++ 소스, 카메라와 조명, 오리지널 음악과 환경음, 마지막 타이틀 이미지, MP4 제작 도구가 들어 있습니다. 위 이미지는 14.8초 지점의 렌더 프레임입니다. 완성된 영화 파일은 Mac에서 아래 명령으로 만듭니다.

## 샘플 장면

본편의 시간 순서대로 고른 여섯 장입니다. 각 이미지를 클릭하면 2592 × 1080 크기로 볼 수 있습니다.

<table>
  <tr>
    <td width="50%">
      <a href="docs/stills/waterline.jpg?raw=true"><img src="docs/stills/waterline.jpg" alt="잔잔한 수면 위로 드러난 작은 돌과 물결에 비친 가느다란 금빛 선들"></a><br>
      <sub>00:02.4</sub> · <b>수면 위의 돌</b>
    </td>
    <td width="50%">
      <a href="docs/stills/ridge.jpg?raw=true"><img src="docs/stills/ridge.jpg" alt="눈 덮인 능선 너머로 구름 속까지 솟아 있는 검은 장벽"></a><br>
      <sub>00:24.0</sub> · <b>설산 너머의 장벽</b>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <a href="docs/stills/threshold.jpg?raw=true"><img src="docs/stills/threshold.jpg" alt="두 거대한 벽을 잇는 구조물의 아랫면을 따라 빛나는 금빛 선"></a><br>
      <sub>00:33.3</sub> · <b>금빛 관문</b>
    </td>
    <td width="50%">
      <a href="docs/stills/ascent.jpg?raw=true"><img src="docs/stills/ascent.jpg" alt="수직으로 솟은 벽 아래에서 올려다본 두 개의 거대한 곡선과 역광"></a><br>
      <sub>00:42.8</sub> · <b>수직 상승</b>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <a href="docs/stills/cloudbreak.jpg?raw=true"><img src="docs/stills/cloudbreak.jpg" alt="구름을 뚫고 솟은 기둥 사이로 햇살이 비스듬히 쏟아지는 풍경"></a><br>
      <sub>00:51.7</sub> · <b>구름 위의 기둥들</b>
    </td>
    <td width="50%">
      <a href="docs/stills/rings.jpg?raw=true"><img src="docs/stills/rings.jpg" alt="구름 위에서 빛을 가리는 검은 구체와 그 주위를 두른 거대한 고리들"></a><br>
      <sub>00:56.6</sub> · <b>빛을 가린 구체</b>
    </td>
  </tr>
</table>

## Mac에서 시작하기

[Homebrew](https://brew.sh/)와 Xcode Command Line Tools가 필요합니다. `clang++` 또는 `make`가 없으면 터미널에서 `xcode-select --install`을 먼저 실행하세요. 아래 명령은 Apple Silicon과 Intel Mac 모두 같은 방식으로 사용합니다.

```bash
git clone https://github.com/ev3rlit/astra-second-horizon.git
cd astra-second-horizon
brew install embree libomp ffmpeg
./Astra.command check
```

`check`는 두 렌더러를 컴파일하고 Embree 4, 병렬 처리, FFmpeg 인코더, 음원과 타이틀을 검사합니다. 실제 장면은 렌더링하지 않습니다. `python3`가 없는 환경에서는 `brew install python`으로 추가하세요.

### 본편 만들기

```bash
./Astra.command master
```

최종 파일은 **`exports/GPT-6.3-Astra.mp4`**입니다. 실행 중에만 macOS의 자동 유휴 잠자기를 억제합니다. 노트북은 전원을 연결하고 덮개를 열어 두세요. 저장 공간은 마스터 기준 약 22 GB 이상을 권장합니다.

이 프로그램은 Embree와 OpenMP로 **CPU**에서 빛의 경로를 계산합니다. Metal GPU 가속은 사용하지 않습니다. 9개 장면의 2,160프레임과 6초간 유지되는 마지막 타이틀 한 장으로 구성됩니다. 한 프레임이 평균 30초라면 본편 렌더링에는 약 18시간이 걸립니다. 실제 시간은 Mac 사양과 장면에 따라 달라집니다.

### 먼저 확인하거나 이어서 만들기

터미널에서 `./Astra.command`만 실행하면 메뉴가 열립니다. 필요한 작업을 직접 지정해도 됩니다.

| 명령 | 결과 |
| --- | --- |
| `./Astra.command stills` | 9개 장면에서 한 장씩, 총 9장의 미리보기 PNG |
| `./Astra.command preview` | 960 × 400, 전체 길이와 음악을 확인하는 시안 |
| `./Astra.command hd` | 1920 × 800, 전체 길이의 HD 영상 |
| `./Astra.command master --threads 8` | CPU 작업 스레드를 8개로 지정한 마스터 |
| `./Astra.command master --shot 1` | 첫 장면의 고해상도 프레임만 제작 |
| `./Astra.command status` | 마스터의 장면별 진행 상황과 남은 원본 용량 |
| `./Astra.command encode` | 완성된 마스터 프레임과 음원을 MP4로 결합 |
| `./Astra.command verify` | 최종 MP4의 해상도, 길이, 프레임 수와 전체 디코딩 검사 |

**중단은 Control+C, 재개는 같은 명령을 다시 실행**하면 됩니다. 완성된 프레임은 건너뜁니다. 쓰기가 끝나지 않은 `.part` 파일은 다음 실행에서 다시 만듭니다. 처음부터 다시 만들려면 기존 `work/master` 폴더의 이름을 바꿔 보관한 뒤 실행하세요. 카메라나 물체를 수정했을 때도 이전 프레임과 섞이지 않도록 같은 방법을 사용합니다.

`status`, `encode`, `verify`에 `--profile hd` 또는 `--profile preview`를 붙이면 해당 버전을 선택합니다. `--threads`를 생략하면 Mac의 물리 코어 수를 기준으로 작업합니다.

## 출력 파일

| 경로 | 내용 |
| --- | --- |
| `exports/GPT-6.3-Astra.mp4` | 원본 크기의 마스터, H.264와 AAC |
| `exports/GPT-6.3-Astra-HD.mp4` | HD 영상 |
| `exports/GPT-6.3-Astra-Preview.mp4` | 저해상도 시안 |
| `exports/stills/` | 장면별 미리보기 |
| `work/<버전>/frames/` | 각 버전의 무압축 원본 프레임 |
| `work/<버전>/shot-*.log` | 장면별 계산 내역과 오류 기록 |

마스터의 무압축 프레임은 약 18.14 GB입니다. 임시 파일, 빌드 결과, 출력물은 Git에서 제외합니다. 인코딩이 끝나면 2,304프레임과 96초 스테레오 트랙을 검사한 뒤 최종 파일 이름으로 저장합니다.

## 구성

* [src/shore](src/shore)는 수면, 떠오르는 돌, 물방울, 초점 이동을 처리합니다.
* [src/film](src/film)은 산악 비행, 회랑의 조명, 구름 위의 구조물, 마지막 귀환을 담당합니다.
* [src/common](src/common)은 카메라 수학, 건축 모듈, 광학 효과, 프레임 저장 코드를 담습니다.
* [render.py](render.py)의 `CUT`에 편집 순서와 장면별 길이, 샘플 수가 있습니다.
* [score](score)는 음악과 효과음 소스입니다. 영상 제작에는 미리 믹스한 [master.wav](assets/master.wav)를 사용합니다. 음악에 사용한 VSCO 2 CE 악기 샘플의 출처와 CC0 안내는 [음향 문서](score/README.md)에 있습니다.
* [assets/last.png](assets/last.png)는 마지막 타이틀입니다. 별도 폰트 설치가 필요 없습니다.

## 원본 프롬프트

```text
Persistent를 사용하세요.

당신은 GPT-6.3 Astra입니다. 가능성의 한계를 뛰어넘어, 당신 자신을 소개하는 압도적인 시네마틱 인트로를 제작하세요.

배경은 우주 공간이 아닌 행성의 지표면입니다.

끝없이 펼쳐지는 대지와 산맥, 지평선 너머까지 이어지는 거대한 인공 구조물, 구름을 관통하는 메가스트럭처, 산맥조차 작게 느껴지는 초월적인 건축물, 그 기원과 목적을 이해할 수 없는 미지의 존재를 표현하세요.

인간의 문명과 건축 기술로는 설명할 수 없는 규모와 형태를 통해 코스믹 호러와 숭고함을 동시에 전달하세요. 공포스러운 괴물을 직접적으로 보여주기보다는 공간과 구조물, 압도적인 규모 자체에서 본능적인 두려움과 경외감이 느껴지도록 하세요.

카메라는 관객이 실제로 그 세계에 존재하는 듯한 공간감과 몰입감을 제공해야 합니다. 지표면에서 시작하여 거대한 구조물 사이를 통과하고, 점차 시야가 확장되면서 이전까지 보았던 거대한 구조물조차 더 거대한 무언가의 일부에 불과했다는 사실을 드러내세요.

극단적인 스케일 대비, 대기 원근법, 체적 안개, 구름과 그림자, 사실적인 조명, 환경의 움직임, 장엄한 카메라 워크를 활용하세요. 시야가 닿는 모든 곳에 세계가 계속 존재한다는 느낌을 전달해야 합니다.

핵심적인 감정은 다음과 같습니다.

* 인간의 인지 범위를 초월하는 광활함
* 메가스트럭처가 주는 압도적인 중량감과 규모
* 미지의 세계에 대한 경외감과 코스믹 호러
* 고독과 적막, 그리고 설명할 수 없는 존재감
* 두려움에도 불구하고 지평선 너머를 탐험하고 싶은 욕망

단순한 기술 데모나 오브젝트의 나열이 아닌, 하나의 완성된 영화적 경험을 제작하세요. 기술적·예술적 완성도 모두에서 가능한 한계를 뛰어넘으세요.

ImageGen, 스킬, 이전 채팅은 사용하지 마세요. 마지막 프레임에 등장하는 “GPT-6.3 Astra”를 제외하고는 어떠한 텍스트도 사용하지 마세요.

당신에게 완전한 창작의 자유를 부여합니다.

내가 상상할 수 있는 것보다 더 거대한 세계를 보여주세요. 나를 압도하고, 전율하게 하고, 놀라게 하세요.
```
