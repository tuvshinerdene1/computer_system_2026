#!/bin/bash
# checkall.sh - compare tsh with tshref on every trace, ignoring PIDs
make -s || exit 1
pass=0
for i in $(seq -w 1 16); do
    t=trace$i.txt
    ./sdriver.pl -t $t -s ./tsh    -a "-p" | sed -E 's/\([0-9]+\)/(PID)/g' > /tmp/mine.$i
    ./sdriver.pl -t $t -s ./tshref -a "-p" | sed -E 's/\([0-9]+\)/(PID)/g' > /tmp/ref.$i
    if diff -q /tmp/mine.$i /tmp/ref.$i > /dev/null; then
        echo "trace$i: OK"; pass=$((pass+1))
    else
        echo "trace$i: DIFFERENT"
        diff /tmp/mine.$i /tmp/ref.$i | head -20
    fi
done
echo "$pass/16 traces match"
