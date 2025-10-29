#include <iostream>
#include <unistd.h>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <vector>
#include <fcntl.h>
#include <thread>
#include <bits/stdc++.h>
#include <openssl/sha.h>
#include <arpa/inet.h>

using namespace std;

// g++ client.cpp -o client -lssl -lcrypto

#define BUFFER_SIZE 8000

unordered_map<string, string> fileNameToPath;

void readFile (string filePath, vector<string>& trackerInfo) {
    int fd = open(filePath.c_str(), O_RDONLY);
    if (fd == -1) {
        perror("[ERROR] Opening file failed.");
        return;
    }

    char buffer[BUFFER_SIZE];
    ssize_t bytesRead = read(fd, buffer, BUFFER_SIZE);
    if (bytesRead == -1) {
        perror("[ERROR] Reading file failed.");
        return;
    }

    string str = "";
    while (bytesRead > 0) {
        for (int i = 0; i < bytesRead; i++) {
            if (buffer[i] == '\n') {
                trackerInfo.push_back(str);
                str = "";
            } else {
                str += buffer[i];
            }
        }
        bytesRead = read(fd, buffer, BUFFER_SIZE);
        if (bytesRead == -1) {
            perror("[ERROR] Reading file failed.");
            return;
        }
    }
}

vector<string> splitString (string str) {
    vector<string> words;
    string word = "";
    for (char ch : str) {
        if (ch == ' ') {
            words.push_back(word);
            word = "";
        } else {
            word += ch;
        }
    }
    words.push_back(word);
    return words;
}

string hashToString (const unsigned char* hash, size_t len) {
    string str = "";
    for (int i = 0; i < len; i++) {
        char buf[3];
        snprintf(buf, sizeof(buf), "%02x", hash[i]);
        str.append(buf);
    }
    return str;
}

string calculateSHA (string filePath) {
    int fd = open(filePath.c_str(), O_RDONLY);
    if (fd < 0) {
        perror("[ERROR] File open failed.");
        return "";
    }

    SHA_CTX shaCTX;
    SHA1_Init(&shaCTX);

    // Size of each chunk is 512 KB
    const size_t chunkSize = 512 * 1024;

    unsigned char chunk[chunkSize];
    ssize_t bytesRead = read(fd, chunk, chunkSize);
    while (bytesRead > 0) {
        SHA1_Update(&shaCTX, chunk, bytesRead);
        bytesRead = read(fd, chunk, chunkSize);
    }
    unsigned char hash[SHA_DIGEST_LENGTH];
    SHA1_Final(hash, &shaCTX);

    string result = hashToString(hash, SHA_DIGEST_LENGTH);
    cout << "SHA1 of file " << result << "\n";

    int status = lseek(fd, 0, SEEK_SET);
    if (status < 0) {
        perror("[ERROR] Seeking file failed.");
        return "";
    }

    int chunkNum = 0;
    unordered_map<int, string> chunkNumToHash;
    bytesRead = read(fd, chunk, chunkSize);
    string chunkStr;
    while (bytesRead > 0) {
        SHA1_Init(&shaCTX);
        SHA1_Update(&shaCTX, chunk, bytesRead);
        SHA1_Final(hash, &shaCTX);

        chunkStr = hashToString(hash, SHA224_DIGEST_LENGTH);
        cout << "SHA1 of chunk " << chunkNum << " " << chunkStr << "\n";
        chunkNumToHash[chunkNum] = chunkStr;
        chunkNum++;
        bytesRead = read(fd, chunk, chunkSize);
    }

    int chunkCount = chunkNum;
    result += " ";
    result += to_string(chunkCount);
    result += " ";
    for (int i = 0; i < chunkCount; i++) {
        result += chunkNumToHash[i];
        result += " ";
    }
    return result;
}

bool verifySHA (string filePath, string completeFileHash, int chunkCount, unordered_map<int, string> chunkHash) {
    int fd = open(filePath.c_str(), O_RDONLY);
    if (fd < 0) {
        perror("[ERROR] File open failed.");
        return "";
    }

    SHA_CTX shaCTX;
    SHA1_Init(&shaCTX);

    // Size of each chunk is 512 KB
    const size_t chunkSize = 512 * 1024;
    
    unsigned char chunk[chunkSize];
    ssize_t bytesRead = read(fd, chunk, chunkSize);
    while (bytesRead > 0) {
        SHA1_Update(&shaCTX, chunk, bytesRead);
        bytesRead = read(fd, chunk, chunkSize);
    }
    unsigned char hash[SHA_DIGEST_LENGTH];
    SHA1_Final(hash, &shaCTX);
    string fileHash = hashToString(hash, SHA_DIGEST_LENGTH);

    if (completeFileHash.compare(fileHash) != 0) {
        //cout << "[ERROR] Complete file hash did not match.\n";
        return false;
    }
    cout << "Complete file hash matched.\n";

    int status = lseek(fd, 0, SEEK_SET);
    if (status < 0) {
        perror("[ERROR] Seeking file failed.");
        return "";
    }

    int chunkNum = 0;
    bytesRead = read(fd, chunk, chunkSize);
    string chunkStr;
    while (bytesRead > 0) {
        SHA1_Init(&shaCTX);
        SHA1_Update(&shaCTX, chunk, bytesRead);
        SHA1_Final(hash, &shaCTX);

        chunkStr = hashToString(hash, SHA224_DIGEST_LENGTH);

        if (chunkStr.compare(chunkHash[chunkNum]) != 0) {
            //cout << "[ERROR] Hash for chunk - " << chunkNum << " did not match.\n";
            return false;
        } else {
            cout << "Hash for chunk - " << chunkNum << " matched.\n";
        }
        chunkNum++;
        bytesRead = read(fd, chunk, chunkSize);
    }
    close(fd);
    return true;
}

void servePeer (int peerFD) {
    char message[BUFFER_SIZE];
    memset(message, 0, sizeof(message));

    // receive message from peer - fileName chunkNum 
    ssize_t bytesReceived = recv(peerFD, message, sizeof(message) - 1, 0);
    if (bytesReceived == -1) {
        perror("[ERROR] Receiving message failed.");
        return;
    }

    vector<string> data = splitString(string(message));
    string fileName = data[0];
    int chunkNum = stoi(data[1]);
    cout << "Requested file - " << fileName << " " << " chunk number - " << chunkNum << "\n";

    string path = fileNameToPath[fileName];
    path += "/";
    path += fileName;
    int fd = open(path.c_str(), O_RDONLY);
    if (fd < 0) {
        perror("[ERROR] Opening file failed.");
        return;
    }

    const int chunkSize = 512 * 1024;
    off_t offset = chunkNum * chunkSize;
    int status = lseek(fd, offset, SEEK_SET);
    if (status < 0) {
        perror("[ERROR] Seeking file failed.");
        return;
    }
    
    int bytesRead = 0;
    char buffer[chunkSize];
    memset(buffer, 0, sizeof(buffer));

    while (bytesRead < chunkSize) {
        int bytesToRead = chunkSize - bytesRead;
        int result = read(fd, buffer + bytesRead, bytesToRead);
        if (result < 0) {
            perror("[ERROR] Reading from file failed.");
            return;
        }
        if (result == 0) {
            break;
        }
        cout << "Chunk " << chunkNum << " " << result << " bytes read.\n";

        int sentBytes = 0;
        while (sentBytes < result) {
            status = send(peerFD, buffer + bytesRead + sentBytes, result - sentBytes, 0);
            if (status < 0) {
                perror("[ERROR] Sending data failed.");
                return;
            }
            sentBytes += status;
        }
        cout << "Chunk " << chunkNum << " " << sentBytes << " bytes sent.\n";
        
        bytesRead += result;
    }

    cout << "File - " << fileName << " chunk number - " << chunkNum << " sent successfully.\n"; 

    status = close(peerFD);
    if (status == -1) {
        perror("[ERROR] Closing socket failed.");
        return;
    }
    close(fd);
}

void managePeerConnections (int clientPort) {
    int socketFD = socket(AF_INET, SOCK_STREAM, 0);
    if (socketFD == -1) {
        perror("[ERROR] Socket creation failed.");
        return;
    }

    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(clientPort);

    int status;
    status = bind(socketFD, (sockaddr*) &address, sizeof(address));
    if (status == -1) {
        perror("[ERROR] Binding to socket failed.");
        return;
    }

    status = listen(socketFD, 10);
    if (status == -1) {
        perror("[ERROR] Listening on socket failed.");
        return;
    }

    while (true) {
        //cout << "Waiting for connections ..... \n";

        sockaddr_in peerAddress;
        int addrLen = sizeof(peerAddress);
        int peerFD = accept(socketFD, (sockaddr*) &peerAddress, (socklen_t*) &addrLen);
        if (peerFD == -1) {
            perror("[ERROR] Accepting socket connection failed.");
            return;
        }
        cout << "Peer connected with I/P - " << inet_ntoa(peerAddress.sin_addr) << " port " << ntohs(peerAddress.sin_port) << "\n";
        thread peerThread(servePeer, peerFD);
        peerThread.detach();
    }

    status = close(socketFD);
    if (status == -1) {
        perror("[ERROR] Closing socket failed.");
        return;
    }
}

void downloadChunk (int peerPort, string filePath, string fileName, int chunkNum) {
    cout << "Downloading " << fileName << " chunk number - " << chunkNum << '\n';

    int peerFD = socket(AF_INET, SOCK_STREAM, 0);
    if (peerFD == -1) {
        perror("[ERROR] Socket creation failed.");
        return;
    }

    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(peerPort);

    int status = connect(peerFD, (sockaddr*) &address, sizeof(address));
    if (status == -1) {
        perror("[ERROR] Connecting to peer failed.");
        return;
    }

    // send request for fileName chunkNum
    string message = "";
    message += fileName;
    message += " ";
    message += to_string(chunkNum);
    ssize_t bytesSent = send(peerFD, message.c_str(), message.size(), 0);
    if (bytesSent == -1) {
        perror("[ERROR] Sending message failed.");
    }

    string path = filePath + "/" + fileName;
    int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0777);
    if (fd < 0) {
        perror("[ERROR] Opening file failed.");
        return;
    }

    const int chunkSize = 512 * 1024;
    char buffer[chunkSize];
    memset(buffer, 0, sizeof(buffer));
    int bytesReceived = 0;

    while (bytesReceived < chunkSize) {
        int result = recv(peerFD, buffer + bytesReceived, chunkSize - bytesReceived - 1, 0);
        if (result < 0) {
            perror("[ERROR] Receiving message failed.");
            break;
        }
        if (result == 0) {
            break; // Connection closed by the peer
        }
        buffer[result] = 0;
        bytesReceived += result;
    }
    cout << "Chunk " << chunkNum << " " << bytesReceived << " bytes received.\n";
    
    off_t offset = chunkNum * chunkSize;
    status = lseek(fd, offset, SEEK_SET);
    if (status < 0) {
        perror("[ERROR] Seeking file failed.");
        return;
    }
    status = write(fd, buffer, bytesReceived);
    if (status < 0) {
        perror("[ERROR] Writing file failed.");
        return;
    }
    close(fd);
    close(peerFD);
    cout << fileName << " chunk number - " << chunkNum << " download completed.\n";    
}

int main (int argc, char *argv[]) {
    //cout << calculateSHA("test.pdf") << "\n";

    int socketFD = socket(AF_INET, SOCK_STREAM, 0);
    if (socketFD == -1) {
        perror("[ERROR] Socket creation failed.");
        return 1;
    }

    string clientAddress = argv[1];
    int clientPort = stoi(clientAddress.substr(clientAddress.find(":") + 1));

    thread peerManagementThread(managePeerConnections, clientPort);
    peerManagementThread.detach();

    string trackerInfoPath = argv[2];
    vector<string> trackerInfo;
    readFile(trackerInfoPath, trackerInfo);

    int trackerPort = stoi(trackerInfo[0].substr(trackerInfo[0].find(":") + 1));
    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(trackerPort);

    //cout << "Address family " << address.sin_family << '\n';
    //cout << "Address " << address.sin_addr.s_addr << '\n';
    //cout << "Port " << ntohs(address.sin_port) << '\n';

    int status;
    status = connect(socketFD, (sockaddr*) &address, sizeof(address));
    if (status == -1) {
        perror("[ERROR] Connecting to tracker failed.");
        return 1;
    }

    cout << "Connected to tracker\n";
    char response[BUFFER_SIZE];
    //unordered_map<string, vector<string>> groupToDownloadedFiles;
    vector<string> downloadedFiles;

    while (true) {
        string input = "", message = "", downloadFilePath = "";
        getline(cin, input);
        vector<string> commandList = splitString(input);

        if (commandList[0].compare("login") == 0) {
            string clientPortString = " " + to_string(clientPort);
            input += clientPortString;
        } else if (commandList[0].compare("upload_file") == 0 && commandList.size() == 3) {
            string filePath = commandList[1];
            cout << "File path - " << filePath << '\n';
            int index = -1;
            for (int i = filePath.size() - 1; i >= 0; i--) {
                if (filePath[i] == '/') {
                    index = i;
                    break;
                }
            }
            string fileName = filePath.substr(index + 1);
            cout << "File name - " << fileName << '\n';

            input = commandList[0] + " " + fileName + " " + commandList[2];
            input += " ";
            string shaString = calculateSHA(filePath);
            if (shaString.compare("") == 0) {
                cout << "Invalid file path.\n";
                continue;
            }
            string fileDir = "";
            if (index == -1) {
                // if no dir specified, current dir is file dir
                fileDir = ".";
            } else {
                fileDir = filePath.substr(0, index);
            }
            fileNameToPath[fileName] = fileDir;
            input += shaString;
        } else if (commandList[0].compare("download_file") == 0 && commandList.size() == 4) {
            downloadFilePath = commandList[3];
        }

        ssize_t bytesSent = send(socketFD, input.c_str(), input.size(), 0);
        if (bytesSent == -1) {
            perror("[ERROR] Sending message failed.");
        }

        memset(response, 0, sizeof(response));
        ssize_t bytesReceived = recv(socketFD, response, sizeof(response) - 1, 0);
        if (bytesReceived == -1) {
            perror("[ERROR] Receiving message failed.");
            break;
        }

        string responseStr = string(response);
        //cout << "Length " << responseStr.length() << "\n";
        if (commandList[0].compare("download_file") == 0 && 
            (responseStr.compare("Please login first.") != 0) &&
            (responseStr.compare("Invalid command.") != 0) &&
            (responseStr.compare("Group does not exist.") != 0) &&
            (responseStr.compare("User not part of the group.") != 0) &&
            (responseStr.compare("File does not exist in the group.") != 0)) {
            if (responseStr.size() == 0) {
                cout << "No clients available to share the file.\n";
            } else {
                cout << responseStr << "\n";
                // Read file info from tracker
                string fileName = commandList[2];
                cout << "File name - " << fileName << "\n";
                vector<string> messageList = splitString(responseStr);
                //cout << "MessageList size " << messageList.size() << "\n";
                string completeFileSHA = messageList[0];
                cout << "Complete file SHA - " << completeFileSHA << "\n";
                int chunkCount = stoi(messageList[1]);
                cout << "Chunk count - " << chunkCount << "\n";
                unordered_map<int, string> chunkHash;
                unordered_map<int, int> chunkUsersCount;
                int chunkStartIndex = 2;
                for (int i = 0; i < chunkCount; i++) {
                    chunkHash[i] = messageList[chunkStartIndex + 2 * i];
                    cout << "Chunk " << i << " " << chunkHash[i] << "\n";
                    chunkUsersCount[i] = stoi(messageList[chunkStartIndex + 2 * i + 1]);
                    cout << "Chunk " << i << " is in " << chunkUsersCount[i] << " clients." << "\n";
                }
                unordered_map<int, vector<string>> chunkUserIDs;
                unordered_map<int, vector<int>> chunkUserPorts;
                //vector<int> userPorts;
                //vector<string> userIDs;
                int usersStartIndex = 2 + chunkCount * 2;
                int index = usersStartIndex;
                for (int i = 0; i < chunkCount; i++) {
                    cout << "Chunk " << i << "\n";
                    for (int j = 0; j < chunkUsersCount[i]; j++) {
                        chunkUserIDs[i].push_back(messageList[index]);
                        index++;
                        chunkUserPorts[i].push_back(stoi(messageList[index]));
                        index++;
                        cout << chunkUserIDs[i][j] << " " << chunkUserPorts[i][j] << "\n";
                    }
                }

                vector<thread> downloadThreads;
                for (int i = 0; i < chunkCount; i++) {
                    // Piece Selection
                    // FCFS based selection of peer
                    downloadThreads.emplace_back(downloadChunk, chunkUserPorts[i][0], downloadFilePath, fileName, i);
                    //thread downloadChunkThread(downloadChunk, chunkUserPorts[i][0], downloadFilePath, fileName, i);
                    //downloadChunkThread.detach();
                }
                for (auto& thr : downloadThreads) {
                    thr.join();
                }

                // Verify SHA1 hashes
                string path = downloadFilePath + "/" + fileName;
                bool ver = verifySHA(path, completeFileSHA, chunkCount, chunkHash);
                cout << "File downloaded successfully.\n";
                //groupToDownloadedFiles[commandList[1]].push_back(fileName);
                downloadedFiles.push_back(fileName);
            }
        } else if (commandList[0].compare("show_downloads") == 0 && (responseStr.compare("Please login first.") != 0)) {
            if (downloadedFiles.size() == 0) {
                cout << "No downloads currently present.\n";
            } else {
                for (string fileName : downloadedFiles) {
                    cout << "[D] " << fileName << "\n";
                }
            }
        } else {
            cout << "Response: " << response << '\n';
        }

        if (commandList[0].compare("quit") == 0) {
            break;
        }
    }

    status = close(socketFD);
    if (status == -1) {
        perror("[ERROR] Closing socket failed.");
        return 1;
    }

    return 0;
}