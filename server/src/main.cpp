#include <iostream>
#include <string>
#include <sstream>
#include <memory>
#include <chrono>
#include <vector>
#include <array>
#include <boost/asio.hpp>
#include <leveldb/db.h>
#include <leveldb/iterator.h>

using boost::asio::ip::tcp;

class Session : public std::enable_shared_from_this<Session> {
public:
    Session(tcp::socket socket, leveldb::DB* db)
        : socket_{std::move(socket)}, db_{db} {}

    void start() {
        do_read();
    }

private:
    void do_read() {
        auto self{shared_from_this()};
        boost::asio::async_read_until(socket_, buffer_, '\n',
            [this, self](boost::system::error_code ec, std::size_t length) {
                if (!ec) {
                    std::istream is{&buffer_};
                    std::string line(std::istreambuf_iterator<char>(is), {});
                    line.pop_back();
                    handle_request(line);
                }
            });
    }

    void handle_request(const std::string& line) {
        std::stringstream ss{line};
        std::string command{};
        ss >> command;

        if (command == "SEND") {
            std::string recipient{}, payload{};
            ss >> recipient;
            ss >> payload;
            
            auto timestamp{std::chrono::high_resolution_clock::now().time_since_epoch().count()};
            std::string key{recipient + "::" + std::to_string(timestamp)};

            leveldb::WriteOptions write_options{};
            db_->Put(write_options, key, payload);
            
            do_read();

        } else if (command == "POLL") {
            std::string recipient{};
            ss >> recipient;
            
            std::vector<std::pair<std::string, std::string>> messages{};
            leveldb::Iterator* it{db_->NewIterator(leveldb::ReadOptions())};
            
            for (it->Seek(recipient + "::"); it->Valid() && it->key().starts_with(recipient + "::"); it->Next()) {
                messages.push_back({it->key().ToString(), it->value().ToString()});
            }
            delete it;

            for (const auto& msg : messages) {
                std::string response{"MSG " + msg.second + "\n"};
                boost::asio::write(socket_, boost::asio::buffer(response));
                db_->Delete(leveldb::WriteOptions(), msg.first);
            }
            
            boost::asio::write(socket_, boost::asio::buffer("END\n"));
            socket_.close();
        } else {
            do_read();
        }
    }

    tcp::socket socket_;
    leveldb::DB* db_;
    boost::asio::streambuf buffer_{};
};

class Server {
public:
    Server(boost::asio::io_context& io_context, short port, leveldb::DB* db)
        : acceptor_{io_context, tcp::endpoint(tcp::v4(), port)}, db_{db} {
        do_accept();
    }

private:
    void do_accept() {
        acceptor_.async_accept(
            [this](boost::system::error_code ec, tcp::socket socket) {
                if (!ec) {
                    std::make_shared<Session>(std::move(socket), db_)->start();
                }
                do_accept();
            });
    }

    tcp::acceptor acceptor_;
    leveldb::DB* db_;
};

int main() {
    leveldb::DB* db{};
    leveldb::Options options{};
    options.create_if_missing = true;
    
    leveldb::Status status{leveldb::DB::Open(options, "./server.db", &db)};
    if (!status.ok()) {
        std::cerr << "Unable to open/create LevelDB database: " << status.ToString() << std::endl;
        return 1;
    }
    std::cout << "LevelDB database opened successfully." << std::endl;

    try {
        boost::asio::io_context io_context{};
        Server s{io_context, 8080, db};
        std::cout << "Server started on port 8080..." << std::endl;
        io_context.run();
    } catch (std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
    }

    delete db;
    return 0;
}