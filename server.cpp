// server.cpp
#define _CRT_SECURE_NO_WARNINGS
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <cstdint>
#include <algorithm>

#include "httplib.h"
#include "json.hpp"

using json = nlohmann::json;

// ===== Quy ước quyền bitmask =====
enum Perm : uint8_t { R = 1 << 0, W = 1 << 1, X = 1 << 2 };

static std::vector<std::string> USERS = { "userA", "userB", "admin" };
static std::vector<std::string> FILES = { "file1.txt", "file2.txt", "app.exe" };

// perm[u][f] = 0..7 (R/W/X)
static std::vector<std::vector<uint8_t>> PERM;

// Lưu/đọc file ma trận
static const char* DB_FILE = "matrix.json";

static void init_default_perm() {
    PERM.assign(USERS.size(), std::vector<uint8_t>(FILES.size(), 0));
    // ví dụ quyền mặc định:
    // userA: file1 đọc, file2 không, app execute
    PERM[0][0] = R;
    PERM[0][1] = 0;
    PERM[0][2] = X;

    // userB: file1 RW, file2 R, app -
    PERM[1][0] = (uint8_t)(R | W);
    PERM[1][1] = R;
    PERM[1][2] = 0;

    // admin: RWX tất cả
    for (size_t f = 0; f < FILES.size(); ++f) PERM[2][f] = (uint8_t)(R | W | X);
}

static bool load_db() {
    std::ifstream in(DB_FILE);
    if (!in.good()) return false;
    try {
        json j; in >> j;
        USERS = j.at("users").get<std::vector<std::string>>();
        FILES = j.at("files").get<std::vector<std::string>>();
        auto p = j.at("perm").get<std::vector<std::vector<int>>>();

        PERM.assign(USERS.size(), std::vector<uint8_t>(FILES.size(), 0));
        if (p.size() != USERS.size()) return false;
        for (size_t u = 0; u < USERS.size(); ++u) {
            if (p[u].size() != FILES.size()) return false;
            for (size_t f = 0; f < FILES.size(); ++f) {
                int v = p[u][f];
                if (v < 0) v = 0;
                if (v > 7) v = 7;
                PERM[u][f] = (uint8_t)v;
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

static void save_db() {
    json j;
    j["users"] = USERS;
    j["files"] = FILES;

    std::vector<std::vector<int>> p(USERS.size(), std::vector<int>(FILES.size(), 0));
    for (size_t u = 0; u < USERS.size(); ++u)
        for (size_t f = 0; f < FILES.size(); ++f)
            p[u][f] = (int)PERM[u][f];

    j["perm"] = p;

    std::ofstream out(DB_FILE);
    out << j.dump(2);
}

// bitwise check
static bool allow(size_t u, size_t f, uint8_t need) {
    return (PERM[u][f] & need) == need;
}

static std::string perm_to_str(uint8_t m) {
    std::string s;
    s += (m & R) ? 'R' : '-';
    s += (m & W) ? 'W' : '-';
    s += (m & X) ? 'X' : '-';
    return s;
}

static uint8_t action_to_need(const std::string& action) {
    // Theo đề: mở/sửa/xóa. X dùng nếu bạn muốn mô phỏng "chạy"
    if (action == "open")   return R;
    if (action == "edit")   return W;
    if (action == "delete") return W;
    if (action == "run")    return X;  // tùy chọn
    return 0;
}

int main() {
    // Load DB hoặc tạo mặc định
    if (!load_db()) {
        init_default_perm();
        save_db();
        std::cout << "Created default matrix.json\n";
    }

    httplib::Server svr;

    // Serve static web
    svr.set_mount_point("/", "./public");

    // API: lấy ma trận
    svr.Get("/api/matrix", [](const httplib::Request&, httplib::Response& res) {
        json j;
        j["users"] = USERS;
        j["files"] = FILES;

        std::vector<std::vector<int>> p(USERS.size(), std::vector<int>(FILES.size(), 0));
        for (size_t u = 0; u < USERS.size(); ++u)
            for (size_t f = 0; f < FILES.size(); ++f)
                p[u][f] = (int)PERM[u][f];

        j["perm"] = p;

        res.set_content(j.dump(), "application/json; charset=utf-8");
    });

    // API: cập nhật ma trận (admin save)
    svr.Post("/api/matrix", [](const httplib::Request& req, httplib::Response& res) {
        try {
            auto j = json::parse(req.body);
            auto p = j.at("perm").get<std::vector<std::vector<int>>>();
            if (p.size() != USERS.size()) throw std::runtime_error("bad rows");
            for (size_t u = 0; u < USERS.size(); ++u) {
                if (p[u].size() != FILES.size()) throw std::runtime_error("bad cols");
                for (size_t f = 0; f < FILES.size(); ++f) {
                    int v = p[u][f];
                    if (v < 0) v = 0;
                    if (v > 7) v = 7;
                    PERM[u][f] = (uint8_t)v;
                }
            }
            save_db();
            res.set_content(R"({"ok":true})", "application/json; charset=utf-8");
        } catch (...) {
            res.status = 400;
            res.set_content(R"({"ok":false,"error":"invalid payload"})", "application/json; charset=utf-8");
        }
    });

    // API: login (chọn user)
    svr.Post("/api/login", [](const httplib::Request& req, httplib::Response& res) {
        try {
            auto j = json::parse(req.body);
            std::string user = j.at("user").get<std::string>();
            auto it = std::find(USERS.begin(), USERS.end(), user);
            if (it == USERS.end()) throw std::runtime_error("not found");
            size_t uid = (size_t)std::distance(USERS.begin(), it);

            json out;
            out["ok"] = true;
            out["user_id"] = uid;
            out["user"] = user;
            res.set_content(out.dump(), "application/json; charset=utf-8");
        } catch (...) {
            res.status = 400;
            res.set_content(R"({"ok":false,"error":"invalid user"})", "application/json; charset=utf-8");
        }
    });

    // API: thao tác open/edit/delete (máy ảo)
    svr.Post("/api/action", [](const httplib::Request& req, httplib::Response& res) {
        try {
            auto j = json::parse(req.body);
            size_t uid = j.at("user_id").get<size_t>();
            size_t fid = j.at("file_id").get<size_t>();
            std::string action = j.at("action").get<std::string>();

            if (uid >= USERS.size() || fid >= FILES.size())
                throw std::runtime_error("out of range");

            uint8_t need = action_to_need(action);
            uint8_t have = PERM[uid][fid];
            bool ok = allow(uid, fid, need);

            json out;
            out["ok"] = true;
            out["allowed"] = ok;
            out["user"] = USERS[uid];
            out["file"] = FILES[fid];
            out["action"] = action;
            out["need_mask"] = (int)need;
            out["have_mask"] = (int)have;
            out["need"] = perm_to_str(need);
            out["have"] = perm_to_str(have);
            out["explain"] = ok ? "Cho phep" : "Tu choi (thieu quyen)";

            res.set_content(out.dump(), "application/json; charset=utf-8");
        } catch (...) {
            res.status = 400;
            res.set_content(R"({"ok":false,"error":"invalid payload"})", "application/json; charset=utf-8");
        }
    });

    std::cout << "Server running: http://localhost:8080/admin.html\n";
    svr.listen("0.0.0.0", 8080);
    return 0;
}