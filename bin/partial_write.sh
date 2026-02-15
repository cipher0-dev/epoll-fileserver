#!/bin/bash

(
  echo 'writing src/' >&2
  printf "src/"

  sleep 2

  echo 'writing main.c\n' >&2
  printf "main.c\n"

  sleep 2

  echo 'writing src/' >&2
  printf "src/"

  sleep 2

  echo 'writing main.c\n' >&2
  printf "main.c\n"

  sleep 2
) | nc "$1" "$2"
