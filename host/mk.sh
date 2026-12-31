cd "$(dirname "$0")/.."; o=$(mktemp -d); W="-DHOST_DEBUG -O2 -g -Wall -Wno-parentheses -Wno-unused -Wno-misleading-indentation"
for f in host/host.c $1/*.c core/*.c; do [ -f $f ] && gcc $W -c $f -o $o/$(basename $f).o; done 2>&1 | grep -E "error|warning" | head -20
for f in $1/*.cpp; do [ -f $f ] && g++ $W -c $f -o $o/$(basename $f).o; done 2>&1 | grep -E "error|warning" | head -20
g++ -o host/$1 $o/*.o -lm 2>&1 | grep -v "execstack\|GNU-stack\|deprecated"
