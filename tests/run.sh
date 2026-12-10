#!/bin/sh
# Host tests: the whole pack on a computer, under the sanitizers, against a model of the unit's keys, voices, drop and
# disk, its pages drawn by the base's own painting helpers; and the names the compiled pack needs against the base's.
#   OPEN_FIELD=/path/to/open-field sh tests/run.sh      (run from the root of this repository; needs python3 and c++)
# This proves logic on a computer, never behaviour on an OP-1 Field.
set -e
: "${OPEN_FIELD:?set OPEN_FIELD to an open-field checkout}"
export OPEN_FIELD
python3 -B -m unittest discover -s src/tests 2>&1
