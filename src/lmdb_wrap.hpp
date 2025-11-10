#pragma once
#include <lmdb.h>
#include <stdexcept>
#include <string_view>

struct LmdbEnv {
  MDB_env* env{nullptr};
  explicit LmdbEnv(const char* path, size_t mapSize = 1ull << 30) {
    if (mdb_env_create(&env)) throw std::runtime_error("env_create");
    mdb_env_set_maxreaders(env, 128);
    mdb_env_set_mapsize(env, mapSize);
    if (mdb_env_open(env, path, MDB_NOSUBDIR, 0644))
      throw std::runtime_error("env_open");
  }
  ~LmdbEnv() { if (env) mdb_env_close(env); }
  LmdbEnv(const LmdbEnv&) = delete;
  LmdbEnv& operator=(const LmdbEnv&) = delete;
  LmdbEnv(LmdbEnv&& o) noexcept : env(o.env) { o.env = nullptr; }
};

struct LmdbDbi {
  MDB_dbi dbi{};
  LmdbDbi(MDB_txn* txn) {
    if (mdb_dbi_open(txn, nullptr, 0, &dbi))
      throw std::runtime_error("dbi_open");
  }
};

inline bool lmdb_get(MDB_env* env, MDB_dbi dbi, std::string_view key, std::string_view& out) {
  MDB_txn* txn = nullptr;
  if (mdb_txn_begin(env, nullptr, MDB_RDONLY, &txn)) return false;
  MDB_val k{ key.size(), const_cast<char*>(key.data()) };
  MDB_val v{};
  int rc = mdb_get(txn, dbi, &k, &v);
  if (rc == 0) {
    out = std::string_view(static_cast<char*>(v.mv_data), v.mv_size);
    mdb_txn_abort(txn);
    return true;
  }
  mdb_txn_abort(txn);
  return false;
}
