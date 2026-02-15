#!/bin/bash

exec 3<>"/dev/tcp/$1/$2"

echo "connected, writing request then reading slowly..." >&2

# TODO: make big file creation a Makefile target
printf "tmp-big-file.b64\n" >&3

CHUNK_SIZE=1000000

while true; do
  chunk=$(dd bs=1 count=$CHUNK_SIZE <&3)

  if [ -z "$chunk" ]; then
    echo "connection closed" >&2
    break
  fi

  echo "[read $CHUNK_SIZE bytes]" >&2
  sleep 0.1
done
