FROM ubuntu:22.04
RUN apt-get update && apt-get install -y build-essential cmake libboost-all-dev liblmdb-dev curl
WORKDIR /app
COPY . .
RUN cmake -B build && cmake --build build -j$(nproc)
EXPOSE 8080
CMD ["./build/lmdb_http", "./data", "8080"]
