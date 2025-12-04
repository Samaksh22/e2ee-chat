# Use a base image with a C++ compiler
FROM ubuntu:22.04

# Avoid interactive prompts during installation
ENV DEBIAN_FRONTEND=noninteractive

# Install dependencies for building the server
RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    libleveldb-dev \
    libboost-system-dev \
    libboost-thread-dev \
    pkg-config \
    && rm -rf /var/lib/apt/lists/*

# Set the working directory inside the container
WORKDIR /app

# Copy the server's source code into the container
COPY . .

# Build the application
RUN mkdir build && cd build && cmake .. && make

# Set the command to run when the container starts
CMD ["/app/build/server"]