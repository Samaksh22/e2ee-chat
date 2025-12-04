#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <sodium.h>
#include <sqlite3.h>
#include <boost/asio.hpp>

using boost::asio::ip::tcp;

std::string to_hex(const std::vector<unsigned char>& data) {
    std::stringstream ss{};
    ss << std::hex << std::setfill('0');
    for (unsigned char c : data) {
        ss << std::setw(2) << static_cast<int>(c);
    }
    return ss.str();
}

std::vector<unsigned char> from_hex(const std::string& hex) {
    std::vector<unsigned char> bytes{};
    for (unsigned int i = 0; i < hex.length(); i += 2) {
        std::string byteString{hex.substr(i, 2)};
        unsigned char byte{static_cast<unsigned char>(strtol(byteString.c_str(), NULL, 16))};
        bytes.push_back(byte);
    }
    return bytes;
}

static int callback(void* NotUsed, int argc, char** argv, char** azColName) {
    return 0;
}

void execute_sql(sqlite3* db, const std::string& sql) {
    char* zErrMsg{};
    int rc{sqlite3_exec(db, sql.c_str(), callback, 0, &zErrMsg)};
    if (rc != SQLITE_OK) {
        std::cerr << "SQL error: " << zErrMsg << std::endl;
        sqlite3_free(zErrMsg);
    }
}

void initialize_database(sqlite3*& db) {
    if (sqlite3_open("client.db", &db)) {
        std::cerr << "Can't open database: " << sqlite3_errmsg(db) << std::endl;
        exit(1);
    }
    std::string keys_sql{"CREATE TABLE IF NOT EXISTS self_keys (id INTEGER PRIMARY KEY, public_key BLOB, secret_key BLOB);"};
    std::string contacts_sql{"CREATE TABLE IF NOT EXISTS contacts (name TEXT PRIMARY KEY, public_key BLOB);"};
    std::string messages_sql{"CREATE TABLE IF NOT EXISTS messages (id INTEGER PRIMARY KEY, sender TEXT, content TEXT);"};
    execute_sql(db, keys_sql);
    execute_sql(db, contacts_sql);
    execute_sql(db, messages_sql);
}

void initialize_keys(sqlite3* db) {
    sqlite3_stmt* stmt{};
    sqlite3_prepare_v2(db, "SELECT COUNT(*) FROM self_keys WHERE id = 1;", -1, &stmt, NULL);
    sqlite3_step(stmt);
    int count{sqlite3_column_int(stmt, 0)};
    sqlite3_finalize(stmt);

    if (count == 0) {
        std::cout << "Generating new keypair..." << std::endl;
        std::vector<unsigned char> pk(crypto_box_PUBLICKEYBYTES);
        std::vector<unsigned char> sk(crypto_box_SECRETKEYBYTES);
        crypto_box_keypair(pk.data(), sk.data());

        sqlite3_prepare_v2(db, "INSERT INTO self_keys (id, public_key, secret_key) VALUES (1, ?, ?);", -1, &stmt, NULL);
        sqlite3_bind_blob(stmt, 1, pk.data(), pk.size(), SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 2, sk.data(), sk.size(), SQLITE_STATIC);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

std::string self_name{};
sqlite3* db{};

void add_contact(const std::string& name, const std::string& key_hex) {
    sqlite3_stmt* stmt{};
    sqlite3_prepare_v2(db, "INSERT OR REPLACE INTO contacts (name, public_key) VALUES (?, ?);", -1, &stmt, NULL);
    sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_STATIC);
    auto key_bytes{from_hex(key_hex)};
    sqlite3_bind_blob(stmt, 2, key_bytes.data(), key_bytes.size(), SQLITE_STATIC);
    if (sqlite3_step(stmt) == SQLITE_DONE) {
        std::cout << "Contact '" << name << "' added/updated.\n";
    }
    sqlite3_finalize(stmt);
}

void get_self_keys(std::vector<unsigned char>& pk, std::vector<unsigned char>& sk) {
    sqlite3_stmt* stmt{};
    pk.resize(crypto_box_PUBLICKEYBYTES);
    sk.resize(crypto_box_SECRETKEYBYTES);
    sqlite3_prepare_v2(db, "SELECT public_key, secret_key FROM self_keys WHERE id = 1;", -1, &stmt, NULL);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        memcpy(pk.data(), sqlite3_column_blob(stmt, 0), pk.size());
        memcpy(sk.data(), sqlite3_column_blob(stmt, 1), sk.size());
    }
    sqlite3_finalize(stmt);
}

bool get_contact_pk(const std::string& name, std::vector<unsigned char>& pk) {
    sqlite3_stmt* stmt{};
    pk.resize(crypto_box_PUBLICKEYBYTES);
    sqlite3_prepare_v2(db, "SELECT public_key FROM contacts WHERE name = ?;", -1, &stmt, NULL);
    sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_STATIC);
    bool found{false};
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        memcpy(pk.data(), sqlite3_column_blob(stmt, 0), pk.size());
        found = true;
    }
    sqlite3_finalize(stmt);
    return found;
}

void send_message(const std::string& recipient_name, const std::string& message) {
    std::vector<unsigned char> self_pk{}, self_sk{}, recipient_pk{};
    get_self_keys(self_pk, self_sk);
    if (!get_contact_pk(recipient_name, recipient_pk)) {
        std::cout << "Error: Contact '" << recipient_name << "' not found.\n";
        return;
    }

    std::vector<unsigned char> nonce(crypto_box_NONCEBYTES);
    randombytes_buf(nonce.data(), nonce.size());

    std::vector<unsigned char> ciphertext(message.size() + crypto_box_MACBYTES);
    crypto_box_easy(ciphertext.data(), reinterpret_cast<const unsigned char*>(message.c_str()), message.size(), nonce.data(), recipient_pk.data(), self_sk.data());

    std::string payload{to_hex(self_pk) + " " + to_hex(nonce) + " " + to_hex(ciphertext)};
    std::string command{"SEND " + recipient_name + " " + payload + "\n"};

    try {
        boost::asio::io_context io_context{};
        tcp::socket socket{io_context};
        boost::asio::connect(socket, tcp::resolver{io_context}.resolve("relay_server", "8080"));
        boost::asio::write(socket, boost::asio::buffer(command));
        std::cout << "Message sent to server.\n";
    } catch (std::exception& e) {
        std::cerr << "Connection error: " << e.what() << std::endl;
    }
}

void poll_messages() {
    std::string command{"POLL " + self_name + "\n"};
    try {
        boost::asio::io_context io_context{};
        tcp::socket socket{io_context};
        boost::asio::connect(socket, tcp::resolver{io_context}.resolve("relay_server", "8080"));
        boost::asio::write(socket, boost::asio::buffer(command));

        boost::asio::streambuf buffer{};
        while (true) {
            boost::asio::read_until(socket, buffer, '\n');
            std::istream is{&buffer};
            std::string line{};
            std::getline(is, line);

            if (line == "END") break;
            
            std::stringstream ss{line};
            std::string cmd{}, sender_pk_hex{}, nonce_hex{}, ciphertext_hex{};
            ss >> cmd >> sender_pk_hex >> nonce_hex >> ciphertext_hex;
            
            if (cmd == "MSG") {
                auto sender_pk{from_hex(sender_pk_hex)};
                std::vector<unsigned char> self_pk{}, self_sk{};
                get_self_keys(self_pk, self_sk);
                std::vector<unsigned char> decrypted(from_hex(ciphertext_hex).size() - crypto_box_MACBYTES);

                if (crypto_box_open_easy(decrypted.data(), from_hex(ciphertext_hex).data(), from_hex(ciphertext_hex).size(), from_hex(nonce_hex).data(), sender_pk.data(), self_sk.data()) == 0) {
                    std::string message_str(decrypted.begin(), decrypted.end());
                    std::string sender_name{sender_pk_hex.substr(0, 8) + "..."};
                    add_contact(sender_name, sender_pk_hex);
                    std::cout << "\n[New Message] From " << sender_name << ": " << message_str << "\n> " << std::flush;
                }
            }
        }
    } catch (std::exception& e) {
        std::cerr << "Connection error: " << e.what() << std::endl;
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: ./client <your_name>\n";
        return 1;
    }
    self_name = argv[1];

    if (sodium_init() < 0) return 1;

    initialize_database(db);
    initialize_keys(db);

    std::cout << "\n--- E2EE Chat Client for " << self_name << " ---" << std::endl;
    std::cout << "Commands: mykey, add <user> <key>, send <user> <msg>, poll, quit" << std::endl;

    for (std::string line; std::cout << "> " && std::getline(std::cin, line);) {
        std::stringstream ss{line};
        std::string command{};
        ss >> command;

        if (command == "mykey") {
            std::vector<unsigned char> pk{}, sk{};
            get_self_keys(pk, sk);
            std::cout << "Your public key: " << to_hex(pk) << std::endl;
        } else if (command == "add") {
            std::string user{}, key{};
            ss >> user >> key;
            if(user.empty() || key.empty()) std::cout << "Usage: add <user> <key>\n";
            else add_contact(user, key);
        } else if (command == "send") {
            std::string user{}, message{};
            ss >> user;
            std::getline(ss, message);
            if (!message.empty() && message[0] == ' ') message = message.substr(1);
            if(user.empty() || message.empty()) std::cout << "Usage: send <user> <msg>\n";
            else send_message(user, message);
        } else if (command == "poll") {
            poll_messages();
        } else if (command == "quit") {
            break;
        } else if (!command.empty()) {
            std::cout << "Unknown command.\n";
        }
    }

    sqlite3_close(db);
    return 0;
}