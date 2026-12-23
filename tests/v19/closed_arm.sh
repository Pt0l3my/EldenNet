#!/bin/sh
# V19's arm `closed`: the library as it stood before B46 opened the land's past, taken from this repository's history
# rather than kept twice. Run from anywhere in the checkout; it writes tests/v19/arms/closed, which git ignores.
# A later set names another commit and folder: closed_arm.sh <commit> <folder> (V20's arm `before` does).
# V19's own arm no longer loads: the Encyclopedia came after it and names entries it lacks. V19's results are in.
set -eu
root=$(git rev-parse --show-toplevel); cd "$root"
before=${1:-43a8b784}; content=content/eldenring; arm=${2:-tests/v19/arms/closed}
rm -rf "$arm"
# A file that did not exist then: one entry no one meets, since a library file may not be empty.
stand_in() {
  key=${1#"$content/knowledge/lore/"}; key=$(echo "${key%.toml}" | tr / .)
  printf 'schema = 1\n\n[[entry]]\nid = "lore.%s.stand_in"\naudience = ["kind:guide"]\nwhen = ["runes >= 7"]\n' "$key"
  printf 'spoiler = 3\ntopics = ["stand in", "for the file"]\nsrc = ["lore-note:none"]\nlexicon = []\ncontent = "base"\n'
  printf 'drafted = "assisted"\nreview = "V19"\ntext = "This file came later."\n'
}
for f in $(git ls-files "$content/knowledge/lore") "$content/knowledge/aliases.toml"; do
  to="$arm/${f#"$content"/}"; mkdir -p "$(dirname "$to")"
  if git cat-file -e "$before:$f" 2>/dev/null; then git show "$before:$f" > "$to"; else stand_in "$f" > "$to"; fi
  if cmp -s "$to" "$f"; then rm "$to"; fi
done
# A character tied to a line that came later would stop the older library from loading: such a file is the old one too.
for f in $(grep -l '^to *= "lore\.' "$content"/characters/*.toml); do
  if git cat-file -e "$before:$f" 2>/dev/null && ! git show "$before:$f" | cmp -s - "$f"; then
    mkdir -p "$arm/characters"; git show "$before:$f" > "$arm/characters/${f##*/}"
  fi
done
find "$arm" -name '*.toml' | wc -l
