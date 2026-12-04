#!/bin/sh
# Собирает DMG с оформлением: приложение слева, папка Applications справа,
# между ними стрелка на фоне.
#
# Оформление окна Finder хранит .DS_Store, заранее сделанный на маке с
# графической сессией (res/dmg/DS_Store). На сборочной машине окон нет, и
# управлять Finder через AppleScript там нельзя — поэтому готовый файл просто
# кладётся в образ.
#
# Использование: script/make_dmg.sh <путь к .app> <итоговый .dmg> [имя тома]
set -e

APP="$1"
OUT="$2"
VOLUME="${3:-FSNT Client}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

if [ ! -d "$APP" ]; then
    echo "no app bundle at $APP" >&2
    exit 1
fi

STAGING="$(mktemp -d)"
trap 'rm -rf "$STAGING"' EXIT

# Имя внутри образа фиксировано: позиции значков лежат в .DS_Store и привязаны
# к именам, а человеку в окне понятнее «FSNT Client», чем «Throne».
# ditto, а не cp: он переносит расширенные атрибуты и жёсткие ссылки бандла,
# без которых подпись приезжает битой. Символы из бандла вынул deploy_macos.sh:
# удалять что-либо из подписанного бандла нельзя, это срывает печать.
ditto "$APP" "$STAGING/FSNT Client.app"
# Скрывать расширение через SetFile нельзя: он вешает на бандл com.apple.FinderInfo,
# а подпись такого не терпит — codesign сообщает «resource fork, Finder information,
# or similar detritus not allowed», и образ уезжает с сорванной печатью. Finder и
# так прячет .app при настройках по умолчанию.
ln -s /Applications "$STAGING/Applications"

mkdir -p "$STAGING/.background"
cp "$ROOT/res/dmg/background.tiff" "$STAGING/.background/background.tiff"
if [ -f "$ROOT/res/dmg/DS_Store" ]; then
    cp "$ROOT/res/dmg/DS_Store" "$STAGING/.DS_Store"
fi

rm -f "$OUT"
# hdiutil на раннерах macOS изредка отвечает «Resource busy»: том предыдущего
# образа ещё не отцепился, и создание падает на ровном месте. Из-за одной такой
# осечки 04.12.2026 не вышел целый релиз — сборка прошла, упала упаковка.
# Поэтому три попытки с паузой, а между ними отцепляем всё, что подвисло.
for attempt in 1 2 3; do
    if hdiutil create -srcfolder "$STAGING" -volname "$VOLUME" -fs HFS+ \
        -format UDZO -imagekey zlib-level=9 -ov "$OUT" >/dev/null; then
        echo "$OUT"
        exit 0
    fi
    echo "make_dmg: hdiutil failed on attempt $attempt" >&2
    hdiutil detach "/Volumes/$VOLUME" -force >/dev/null 2>&1 || true
    rm -f "$OUT"
    sleep $((attempt * 5))
done
echo "make_dmg: hdiutil failed three times, giving up" >&2
exit 1
