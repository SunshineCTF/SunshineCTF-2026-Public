#!/bin/bash

# Run pwnmake to compile
pwnmake docker-start -j8

# Check if pwnmake was successful so we don't run the old version if the compile failed
if [ $? -ne 0 ]; then
    echo "Error: pwnmake failed. Exiting."
    exit 1
fi

# Run netcat to connect to localhost on port 26067
nc localhost 26067

