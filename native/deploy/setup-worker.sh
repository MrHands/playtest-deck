#!/bin/sh
set -eu
if [ "$#" -lt 1 ]; then
	echo "Usage: setup-worker.sh PYTHON [VENV_DIR] [--download MODEL]" >&2
	exit 2
fi
python=$1
shift
venv="playtest/.venv"
if [ "$#" -gt 0 ] && [ "${1#--}" = "$1" ]; then
	venv=$1
	shift
fi
"$python" -m venv "$venv"
if [ -x "$venv/bin/python" ]; then
	venv_python="$venv/bin/python"
else
	venv_python="$venv/Scripts/python.exe"
fi
"$venv_python" -m pip install --disable-pip-version-check -r playtest/requirements.txt
if [ "$#" -gt 0 ] && [ "$1" = "--download" ]; then
	if [ "$#" -ne 2 ]; then
		echo "--download requires a model name" >&2
		exit 2
	fi
	echo "Explicit model download requested for model: $2"
	"$venv_python" playtest/worker.py --download --model "$2"
else
	echo "Worker environment ready. Model download remains a separate explicit --download action."
fi
