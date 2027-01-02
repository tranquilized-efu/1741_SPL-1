#include <iostream>
#include <string>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <thread>
#include <mutex>

#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>

using namespace std;

// Protect console output between threads
mutex outputMutex;


// Send all data successfully
bool sendAll(int socketFD, const string& message)
{
    size_t totalSent = 0;

    while (totalSent < message.size())
    {
        ssize_t sent = send(
            socketFD,
            message.c_str() + totalSent,
            message.size() - totalSent,
            0
        );

        if (sent <= 0)
            return false;

        totalSent += sent;
    }

    return true;
}


// Handle one connected client
void handleBackendClient(int clientSocket, int port)
{
    char buffer[4096];

    string request;

    // Receive complete request
    while (true)
    {
        ssize_t received = recv(
            clientSocket,
            buffer,
            sizeof(buffer),
            0
        );

        if (received <= 0)
            break;

        request.append(buffer, received);
    }

    // Prepare response
    string response =
        "\nResponse from Backend Server\n"
        "Server Port: " + to_string(port) +
        "\nYour Request: " + request + "\n";

    // Send response
    sendAll(clientSocket, response);

    {
        lock_guard<mutex> lock(outputMutex);

        cout << "Backend " << port
             << " processed a request."
             << endl;
    }

    // Close client connection
    close(clientSocket);
}


// Main backend server
int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        cout << "Usage: ./backend <port>\n";
        return 1;
    }

    signal(SIGPIPE, SIG_IGN);

    int port = atoi(argv[1]);

    // Create TCP socket
    int serverSocket = socket(
        AF_INET,
        SOCK_STREAM,
        0
    );

    if (serverSocket < 0)
    {
        perror("Socket creation failed");
        return 1;
    }

    // Allow port reuse
    int option = 1;

    setsockopt(
        serverSocket,
        SOL_SOCKET,
        SO_REUSEADDR,
        &option,
        sizeof(option)
    );

    // Configure server address
    sockaddr_in serverAddress{};

    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(port);
    serverAddress.sin_addr.s_addr = INADDR_ANY;

    // Bind socket
    if (bind(
        serverSocket,
        (sockaddr*)&serverAddress,
        sizeof(serverAddress)
    ) < 0)
    {
        perror("Bind failed");

        close(serverSocket);
        return 1;
    }

    // Start listening
    if (listen(serverSocket, 20) < 0)
    {
        perror("Listen failed");

        close(serverSocket);
        return 1;
    }

    cout << "Backend server running on port "
         << port << endl;


    // Store worker threads
    vector<thread> clientThreads;


    // Accept clients continuously
    while (true)
    {
        sockaddr_in clientAddress{};

        socklen_t clientLength =
            sizeof(clientAddress);

        int clientSocket = accept(
            serverSocket,
            (sockaddr*)&clientAddress,
            &clientLength
        );

        if (clientSocket < 0)
        {
            perror("Accept failed");
            continue;
        }

        // Create a separate thread for each client
        clientThreads.emplace_back(
            handleBackendClient,
            clientSocket,
            port
        );
    }

    // This section is reached only if the loop ends.
    for (auto& t : clientThreads)
    {
        if (t.joinable())
            t.join();
    }

    close(serverSocket);

    return 0;
}
