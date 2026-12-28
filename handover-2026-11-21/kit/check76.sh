#!/bin/bash
# The whole check of package 76, in its own worktree (p76/wt, detached at the commit given as $1 on the first
# start; read label .81, trials label .82). Goes on where it was when started again. GCC first (short), then all.
S=/tmp/claude-0/s/673202702535/scratchpad; W=$S/p76/wt; V=$S/verify-76; mkdir -p $V; M=$V/chain.log
[ -d $W ] || git -C /home/user/eldennet-next worktree add -q --detach $W ${1:?commit} || exit 9
cd $W || exit 9; [ -z "$1" ] || [ "$(git rev-parse HEAD)" = "$(git rev-parse $1)" ] || { echo "the worktree stands at another commit" >> $M; exit 9; }
[ -z "$(git status --porcelain --untracked-files=no)" ] || { echo "the worktree is changed" >> $M; exit 9; }
export CCACHE_DIR=$S/ccache; unset TMPDIR
v() { nice python3 -I tools/verify/verify.py run --work $V --label 0.1.0-lodestar.81 --trial-label 0.1.0-lodestar.82 "$@" --ccache --jobs ${J:-4} --lanes ${L:-3} >> $V/out.log 2>&1; }
v --stages gcc || { echo "$(date -u +%H:%M) gcc failed" >> $M; }
v && echo "$(date -u +%H:%M) WHOLE passed" >> $M || echo "$(date -u +%H:%M) WHOLE failed" >> $M
