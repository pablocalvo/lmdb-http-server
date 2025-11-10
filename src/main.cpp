#include <boost/asio.hpp>
#include <iostream>
#include <thread>
#include <string>
#include <charconv>
#include "lmdb_wrap.hpp"

using boost::asio::ip::tcp;
using namespace std::literals;

static std::string_view parse_id(std::string_view req) {
  auto pos = req.find("GET /?id=");
  if (pos == std::string_view::npos) return {};
  pos += 9;
  size_t end = pos;
  while (end < req.size()) {
    char c = req[end];
    if (c == ' ' || c == '&' || c == '\r' || c == '\n') break;
    end++;
  }
  return req.substr(pos, end - pos);
}

static std::string http_ok(std::string_view body) {
  std::string res;
  res.reserve(64 + body.size());
  res += "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: ";
  res += std::to_string(body.size());
  res += "\r\nConnection: close\r\n\r\n";
  res.append(body);
  return res;
}
static std::string http_notfound() {
  return "HTTP/1.1 404 Not Found\r\nContent-Type: text/plain\r\nContent-Length: 9\r\nConnection: close\r\n\r\nNot Found";
}
static std::string http_badreq() {
  return "HTTP/1.1 400 Bad Request\r\nContent-Type: text/plain\r\nContent-Length: 11\r\nConnection: close\r\n\r\nBad Request";
}

int main(int argc, char** argv) {
  const char* dbpath = (argc > 1) ? argv[1] : "data";
  uint16_t port = (argc > 2) ? static_cast<uint16_t>(std::stoi(argv[2])) : 8080;

  try {
    LmdbEnv env(dbpath);
    MDB_txn* txn = nullptr;
    if (mdb_txn_begin(env.env, nullptr, 0, &txn)) throw std::runtime_error("txn_begin");
    LmdbDbi dbi(txn);
    mdb_txn_commit(txn);

    boost::asio::io_context io;
    tcp::acceptor acceptor(io, tcp::endpoint(tcp::v4(), port));

    auto do_accept = [&](auto& self_ref) {
      acceptor.async_accept([&](boost::system::error_code ec, tcp::socket sock) {
        if (!ec) {
          auto sp = std::make_shared<tcp::socket>(std::move(sock));
          auto buf = std::make_shared<boost::asio::streambuf>();
          boost::asio::async_read_until(*sp, *buf, "\r\n\r\n",
            [sp, buf, &env, dbi](boost::system::error_code ec2, std::size_t) {
              if (!ec2) {
                auto data = buf->data();
                std::string req(boost::asio::buffers_begin(data), boost::asio::buffers_end(data));
                auto id = parse_id(req);
                std::string response;
                if (id.empty()) {
                  response = http_badreq();
                } else {
                  for (char c : id) { if (c < 32 || c > 126) { response = http_badreq(); goto send; } }
                  {
                    std::string_view val;
                    if (lmdb_get(env.env, dbi.dbi, id, val)) {
                      response = http_ok(val);
                    } else {
                      response = http_notfound();
                    }
                  }
                }
              send:
                boost::asio::async_write(*sp, boost::asio::buffer(response),
                  [sp](boost::system::error_code, std::size_t) { sp->shutdown(tcp::socket::shutdown_both); });
              }
            });
        }
        self_ref(self_ref);
      });
    };
    do_accept(do_accept);

    const unsigned n = std::max(2u, std::thread::hardware_concurrency());
    std::vector<std::jthread> threads;
    threads.reserve(n - 1);
    for (unsigned i = 0; i < n - 1; ++i) threads.emplace_back([&] { io.run(); });
    std::cout << "Listening on http://0.0.0.0:" << port << " (LMDB path: " << dbpath << ")\n";
    io.run();
  } catch (const std::exception& e) {
    std::cerr << "Fatal: " << e.what() << "\n";
    return 1;
  }
}
