#!/bin/bash
# Runs every test of the app part. Stops at the first failure.
set -euo pipefail
cd "$(dirname "$0")"

echo "== Shared rules"
python3 shared/make_vectors.py --check
python3 shared/make_icon.py --check
python3 shared/check_links.py
echo "== Fake frame"
(cd fake-frame && python3 -m unittest)
for app in ios android; do
  if [ -x "$app/test.sh" ]; then
    echo "== $app"
    "$app/test.sh"
  else
    echo "== $app: no test.sh here yet, NOT tested"
  fi
done
echo "All done."
