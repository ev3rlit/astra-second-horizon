# 음악과 환경음

영상 전체에 쓰인 96초 스테레오 믹스는 [assets/master.wav](../assets/master.wav)에 있습니다. 영상만 만들 때는 이 폴더의 코드를 실행할 필요가 없습니다.

소리를 수정하려면 저장소 최상위에서 다음 명령을 실행하세요. 첫 실행에서 약 340 MB의 [VSCO 2 Community Edition](https://github.com/sgossner/VSCO-2-CE) 샘플을 받습니다. Python 3.11 이상을 권장합니다. 샘플 버전과 SHA-256은 [samples.json](samples.json)에 고정했습니다. 출처는 Sam Gossner와 Simon Dalzell의 VSCO 2 CE이며 [CC0 1.0](VSCO-CC0.txt)을 적용합니다.

```bash
cd score
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt
python fetch.py
python orchestra.py
python elements.py
python scale.py
python glass.py
python master.py
```

| 파일 | 담당하는 소리 |
| --- | --- |
| `studio.py` | 음정, 공간 잔향, 소리가 양쪽 귀에 도달하는 시간차 |
| `orchestra.py` | 현악기, 금관악기, 타악기, 합성한 무가사 코러스 |
| `elements.py` | 물방울, 바람, 기둥 옆을 지날 때의 소리 |
| `scale.py` | 저주파의 움직임과 거대한 구조물의 공명 |
| `glass.py` | 금속성 고배음과 미세한 파편음 |
| `master.py` | 네 트랙의 음량 변화, 음색 조정, 피크 제한과 최종 믹스 |

결과는 이 폴더에 `master.wav`로 저장됩니다. 원하는 소리인지 확인한 뒤 최상위 `assets/master.wav`에 복사하고 `./Astra.command encode`를 실행하면 기존 프레임을 그대로 사용할 수 있습니다. `check`는 처음 배포한 에셋의 체크섬을 검사하므로 음원을 교체한 경우에는 변경 사실을 알립니다.

부동소수점 연산과 라이브러리 버전에 따라 재생성한 파형에는 작은 차이가 생길 수 있습니다.
