#!/bin/bash
# Serial terminal for the SSH terminal board that does not reset it. Exit with Ctrl+].
# Every key goes to the board, Ctrl+C and Ctrl+T included. See monitor.py for the why.
exec python3 "$(dirname "$0")/monitor.py" "$@"
