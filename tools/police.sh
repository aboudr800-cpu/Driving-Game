#!/bin/sh
# The same as police.mjs, spread over the computer's cores: tools/police.sh "maps" "levels" "kinds" seeds seconds traffic
for m in $1; do for l in $2; do for k in $3; do echo "$m $l $k $4 $5 ${6:-1}"; done; done; done | xargs -P "$(nproc)" -L 1 node "$(dirname "$0")/police.mjs" | sort
