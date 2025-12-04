# End-to-End Encrypted (E2EE) Chat System

A high-performance, terminal-based chat application built with Modern C++ (C++17). It features 100% end-to-end encryption, ensuring that the server only relays encrypted blobs and never sees plaintext messages.

## Features

- **End-to-End Encryption**: Messages are encrypted on the client side using Libsodium (Curve25519XSalsa20Poly1305) before being sent.
- **Asynchronous Networking**: Built using Boost.Asio for efficient, non-blocking communication.
- **Persistent Queuing**: The relay server uses LevelDB to store messages for offline users until they come online to poll.
- **Local Storage**: Clients use SQLite to securely store their keypairs, contacts, and message history locally.
- **Dockerized**: Fully containerized setup with Docker Compose for easy deployment and testing.

## Tech Stack

- **Language**: C++17
- **Cryptography**: Libsodium
- **Networking**: Boost.Asio
- **Databases**: LevelDB (Server), SQLite3 (Client)
- **Build System**: CMake
- **Containerization**: Docker & Docker Compose

## Prerequisites

- Docker
- Docker Compose

## Getting Started

### 1. Build and Start the System

Use Docker Compose to build the client and server images and start the network.
```bash
# Build the project
docker-compose build

# Run server and clients in the background
docker-compose up -d
```

### 2. Enter a Client Container

To interact with the chat, you need to enter the shell of a client container (e.g., Alice).
```bash
docker-compose exec client_alice bash
```

### 3. Run the Chat Application

Start the client application by providing a unique username.
```bash
# Usage: ./client <username>
./client Alice
```

## Usage Commands

Once inside the application, you can use the following commands:

| Command | Description |
|---------|-------------|
| `mykey` | Displays your public key (share this with others). |
| `add <user> <key>` | Adds a contact. You need their name and public key. |
| `send <user> <msg>` | Encrypts and sends a message to a saved contact. |
| `poll` | Connects to the server to retrieve and decrypt new messages. |
| `quit` | Exits the client application. |

## Example Workflow

**User A (Alice):**
```
> mykey
Your public key: a1b2c3... (share this with Bob)
```

**User B (Bob):**
```
> add Alice a1b2c3...
> send Alice Hello, this is a secure message!
```

**User A (Alice):**
```
> poll
[New Message] From Bob: Hello, this is a secure message!
```

## Project Structure

- `/client`: Source code for the chat client. Handles encryption, SQLite storage, and user input.
- `/server`: Source code for the relay server. Handles message storage in LevelDB and client requests.
- `docker-compose.yml`: Defines the `relay_server`, `client_alice`, and `client_bob` services.

## Clean Up

To stop the containers and remove all data volumes:
```bash
docker-compose down -v
```

## License

This project is open source and available under the [MIT License](LICENSE).

## Contributing

Contributions are welcome! Please feel free to submit a Pull Request.

## Security Notice

This is an educational project demonstrating E2EE concepts. For production use, please conduct a thorough security audit and consider additional features like key verification, forward secrecy, and authenticated key exchange.
