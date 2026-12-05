#!/bin/sh
# optsweep.sh OUTDIR SRCFILE "fn1 fn2 ..." : compile SRCFILE (a src/ or src/lib/ module) under 34 option sets,
# each into its own new OUTDIR/<n>/ (nothing is deleted), and print fndiff instruction diffs per function.
# A diagnostic (MATCHING.md "Option sweep"): the game is plain -ox.
cd "$(dirname "$0")/../../.."
out=$1; src=$2; fns=$3
M=$(basename $src .c | tr a-z A-Z)
i=0
while IFS= read -r opts; do
  i=$((i+1)); W=$out/$i; mkdir -p $W
  cp src/rrr.h $W/RRR.H; cp $src $W/$M.C
  reverse-engineering/tools/wc/wcc.sh $W $M.C -bt=dos -3r -s $opts -fo=$M.OBJ >/dev/null 2>&1
  line=$(printf '%-16s' "$opts")
  if [ ! -f $W/$M.OBJ ]; then echo "$line no obj"; continue; fi
  for f in $fns; do
    r=$(.work/venv/bin/python reverse-engineering/tools/wc/fndiff.py rrr $W/$M.OBJ $f 2>&1 | tail -1 | grep -oE '[0-9]+ instruction diffs' | cut -d' ' -f1)
    line="$line $f=${r:-?}"
  done
  echo "$line"
done <<OPTS
-ox
-oneatx
-otexan
-oxa
-onatx
-oaxt
-oilrt
-oxl+
-ox -ol+
-ox -oi+
-ox -oc
-ox -of
-ox -of+
-ox -oe=40
-ox -oe=100
-os
-ot
-ox -zp1
-ox -zp4
-ox -fpi87
-ox -fp3
-ox -fp5
-ox -j
-ox -ei
-ox -zu
-ox -zdp
-ox -zc
-ox -ri
-ox -r
-ox -d1
-ox -sg
-ox -mf
-ox -zm
-ox -zz
OPTS
