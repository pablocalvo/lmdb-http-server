# LMDB Lock-Free HTTP Server

A minimal high-performance HTTP server written in modern C++20.  
It receives web requests like `GET /?id=123`, queries an LMDB database,  
and responds with the associated string value.

## Features
- Boost.Asio asynchronous I/O
- LMDB backend (zero-copy memory-mapped reads)
- Lock-free multi-threaded reads
- RAII and move semantics
- CMake build

## Build & Run
```bash
mkdir build && cd build
cmake ..
make -j$(nproc)
./lmdb_http ./data 8080
curl "http://127.0.0.1:8080/?id=mykey"
```
