#!/bin/bash
set -eu
cd "$(dirname "$0")"
if [ "$(uname -s)" = "Darwin" ]; then
  if [ "$(uname -m)" = "arm64" ]; then
    PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
  else
    PATH="/usr/local/bin:/opt/homebrew/bin:$PATH"
  fi
  export PATH
fi
if [ "$#" -eq 0 ]; then
  printf '%s\n' 'Astra — The Second Horizon' '' \
    '1. 빌드 및 설치 확인' '2. 장면별 스틸 9장' '3. 전체 미리보기 960×400' \
    '4. HD 1920×800' '5. 마스터 2592×1080' '6. 마스터 진행 상황' '0. 종료'
  read -r -p '번호를 선택하세요 [1]  ' choice
  case "${choice:-1}" in
    0) exit 0 ;;
    1) set -- check ;;
    2) set -- stills ;;
    3) set -- preview ;;
    4) set -- hd ;;
    5) set -- master ;;
    6) set -- status ;;
    *) echo '목록의 번호를 입력해 주세요.'; exit 2 ;;
  esac
fi
if [ "$(uname -s)" = "Darwin" ] && [ -x /usr/bin/caffeinate ]; then
  exec /usr/bin/caffeinate -i python3 render.py "$@"
fi
exec python3 render.py "$@"
