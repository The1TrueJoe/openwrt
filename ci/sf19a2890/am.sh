#!/bin/sh
# am.sh PATCH...: git am each patch; when one fails only because its
# MAINTAINERS context moved, apply the rest of it and place its MAINTAINERS
# additions by title (add-maintainers.py), keeping one commit per patch.
H=$(dirname "$(realpath "$0")")
for f in "$@"; do
  git am -q "$f" && continue
  git am --abort
  git am -q --exclude=MAINTAINERS "$f" || { git am --abort; echo "::error::$(basename "$f") does not apply"; exit 1; }
  if grep -q '^diff --git a/MAINTAINERS' "$f"; then
    python3 "$H/add-maintainers.py" MAINTAINERS "$f" || exit 1
    git commit -q --amend --no-edit MAINTAINERS
    echo "::notice::$(basename "$f"): MAINTAINERS context moved; entries placed by title"
  fi
done
