#!/bin/bash
# checkpatch --strict from linux-next on one series' patches. Run from the
# top of a kernel tree: checkpatch.pl <series-dir> [checkpatch options]
# Fails on any ERROR, and on any WARNING or CHECK not in the allow-list.
set -e
dir=$1; shift
series=$(basename "$dir")
cp=$(mktemp -d)
for f in scripts/checkpatch.pl scripts/spelling.txt scripts/const_structs.checkpatch localversion-next; do
	"$(dirname "$0")/next-file.sh" $f > "$cp/$(basename $f)"
done
echo "checkpatch from linux$(cat $cp/localversion-next)"

# series/patch/type/count. ENOTSUPP: the pinconf core requires it.
allowed="
03-pinctrl/0002/WARNING:ENOTSUPP/2
"
# checkpatch looks up every commit id the patches cite, so each must be in
# the shallow clone
ids=$(grep -hoE '^(Fixes: |.*\<commit )[0-9a-f]{12,40}( \(|$)' "$dir"/*.patch |
	grep -oE '[0-9a-f]{12,40}' | sort -u)
mirror=$(git remote get-url origin | sed "s|^$KORG|$KMIRROR|")
for id in $ids; do
	# Fetch just the commit: the full id from GitHub, then the commit from
	# kernel.org or its mirror (kernel.org refuses connections at times)
	if ! git rev-parse -q --verify "$id^{commit}" >/dev/null; then
		full=$(curl -fsS ${GITHUB_TOKEN:+-H "Authorization: Bearer $GITHUB_TOKEN"} \
			"https://api.github.com/repos/torvalds/linux/commits/$id" | jq -r .sha) || true
		[ -n "$full" ] && { git fetch -q --depth=1 origin "$full" ||
			git fetch -q --depth=1 "$mirror" "$full"; } || true
	fi
	d=500
	until git rev-parse -q --verify "$id^{commit}" >/dev/null; do
		[ "$(git rev-parse --is-shallow-repository)" = true ] && [ $d -le 64000 ] ||
			{ echo "::error::commit $id is not in this tree"; exit 1; }
		git fetch -q --deepen=$d origin
		d=$((d * 2))
	done
	echo "cited: $(git log -1 --format='%h ("%s")' "$id")"
done

fail=0
for p in "$dir"/*.patch; do
	n=$(basename "$p" | cut -c1-4)
	perl "$cp/checkpatch.pl" --strict --show-types "$@" "$p" > "$cp/out" || true
	cat "$cp/out"
	while read -r c t; do
		if grep -qx "$series/$n/$t/$c" <<< "$allowed"; then
			echo "allowed: $series patch $n $t x$c"
		else
			echo "::error::$series patch $n: $t x$c"; fail=1
		fi
	done < <(grep -oE '^(ERROR|WARNING|CHECK):[A-Z0-9_]+' "$cp/out" | sort | uniq -c)
done
rm -rf "$cp"
exit $fail
