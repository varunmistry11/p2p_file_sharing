#include <iostream>
#include <unistd.h>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <vector>
#include <fcntl.h>
#include <thread>
#include <bits/stdc++.h>
#include <arpa/inet.h>

using namespace std;

#define BUFFER_SIZE 8000

unordered_map<string, string> userPassword;
unordered_map<string, bool> loggedInUsers;
unordered_map<string, vector<string>> groupNumToMembers;
unordered_map<string, vector<string>> groupNumToRequests;
unordered_map<string, string> userToPort;
unordered_map<string, vector<pair<string, string>>> groupToFiles;
unordered_map<string, int> fileToChunkCount;
unordered_map<string, unordered_map<int, string>> fileToChunkHash;
unordered_map<string, string> fileToUser;
unordered_map<string, unordered_map<int, vector<string>>> fileChunkToUsers;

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

void serveClient (int clientFD) {
    cout << "Serving client\n";

    char buffer[BUFFER_SIZE];
    string userID = "";

    while (true) {
        string response;
        //cout << "Before receive\n";
        memset(buffer, 0, sizeof(buffer));
        ssize_t bytesReceived = recv(clientFD, buffer, sizeof(buffer) - 1, 0);
        if (bytesReceived == -1) {
            perror("[ERROR] Receiving message failed.");
            break;
        } 

        cout << "Client message: " << buffer << "\n";

        vector<string> commandList = splitString(buffer);
        if (commandList[0].compare("quit") == 0) {
            response = "Client quit acknowledged";
        } else {
            if (commandList[0].compare("login") != 0 && commandList[0].compare("create_user") != 0) {
                if (userID.size() == 0 || !loggedInUsers[userID]) {
                    response = "Please login first.";
                    ssize_t sent = send(clientFD, response.c_str(), response.size(), 0);
                    if (sent == -1) {
                        perror("[ERROR] Sending message failed.");
                    }
                    continue;
                }
            }

            if (commandList[0].compare("create_user") == 0) {
                if (commandList.size() != 3) {
                    response = "Invalid command.";
                } else if (userPassword.count(commandList[1])) {
                    response = "User already exists.";
                } else {
                    userPassword[commandList[1]] = commandList[2];
                    response = "User created.";
                }
            } else if (commandList[0].compare("login") == 0) {
                if (commandList.size() != 4) {
                    response = "Invalid command.";
                } else if (!userPassword.count(commandList[1])) {
                    response = "User does not exist.";
                } else {
                    if (loggedInUsers[commandList[1]]) {
                        response = "User already logged in.";
                    } else {
                        if (userPassword[commandList[1]].compare(commandList[2]) == 0) {
                            userID = commandList[1];
                            loggedInUsers[userID] = 1;
                            userToPort[userID] = commandList[commandList.size() - 1];
                            response = "User logged in successfully.";
                        } else {
                            response = "Incorrect password.";
                        }
                    }
                }
            } else if (commandList[0].compare("create_group") == 0) {
                if (commandList.size() != 2) {
                    response = "Invalid command.";
                } else {
                    if (groupNumToMembers.find(commandList[1]) != groupNumToMembers.end()) {
                        response = "Group already exists.";
                    } else {
                        groupNumToMembers[commandList[1]].push_back(userID);
                        response = "Group created successfully.";
                    }
                }
            } else if (commandList[0].compare("join_group") == 0) {
                if (commandList.size() != 2) {
                    response = "Invalid command.";
                } else {
                    if (!groupNumToMembers.count(commandList[1])) {
                        response = "Group does not exist.";
                    } else {
                        vector<string> members = groupNumToMembers[commandList[1]];
                        bool isUserPartOfGroup = false;
                        for (int i = 0; i < members.size(); i++) {
                            if (members[i].compare(userID) == 0) {
                                isUserPartOfGroup = true;
                                break;
                            }
                        }
                        if (isUserPartOfGroup) {
                            response = "User already part of group.";
                        } else {
                            vector<string> currentRequests = groupNumToRequests[commandList[1]];
                            bool requestAlreadyMade = false;
                            for (string user : currentRequests) {
                                if (user.compare(userID) == 0) {
                                    requestAlreadyMade = true;
                                    break;
                                }
                            }
                            if (requestAlreadyMade) {
                                response = "Group join request for user already exists.";
                            } else {
                                groupNumToRequests[commandList[1]].push_back(userID);
                                response = "Group join request made successfully.";
                            }
                        }
                    }
                }
            } else if (commandList[0].compare("leave_group") == 0) {
                if (commandList.size() != 2) {
                    response = "Invalid command.";
                } else {
                    if (!groupNumToMembers.count(commandList[1])) {
                        response = "Group does not exist.";
                    } else {
                        vector<string> members = groupNumToMembers[commandList[1]];
                        bool isUserPartOfGroup = false;
                        for (int i = 0; i < members.size(); i++) {
                            if (members[i].compare(userID) == 0) {
                                isUserPartOfGroup = true;
                                break;
                            }
                        }
                        if (!isUserPartOfGroup) {
                            response = "User not part of the group.";
                        } else {
                            if (members.size() == 1) {
                                groupNumToMembers.erase(commandList[1]);
                                groupNumToRequests.erase(commandList[1]);
                                response = "Group deleted as user was last member of group.";
                            } else {
                                vector<string> newGroup;
                                for (string member : members) {
                                    if (member.compare(userID) != 0) {
                                        newGroup.push_back(member);
                                    }
                                }
                                groupNumToMembers[commandList[1]] = newGroup;
                                response = "User has left the group.";
                            }
                        }
                    }
                }
            } else if (commandList[0].compare("list_requests") == 0) {
                if (commandList.size() != 2) {
                    response = "Invalid command.";
                } else {
                    if (!groupNumToMembers.count(commandList[1])) {
                        response = "Group does not exist.";
                    } else {
                        bool isUserGroupOwner = (groupNumToMembers[commandList[1]][0].compare(userID) == 0);
                        if (isUserGroupOwner) {
                            if (!groupNumToRequests.count(commandList[1]) || groupNumToRequests[commandList[1]].size() == 0) {
                                response = "No group join requests available.";
                            } else {
                                response = "";
                                for (string user : groupNumToRequests[commandList[1]]) {
                                    response += user;
                                    response += " ";
                                }
                            }
                        } else {
                            response = "User is not group owner. Only group owner can view requests.";
                        }
                    }
                }
            } else if (commandList[0].compare("accept_request") == 0) {
                if (commandList.size() != 3) {
                    response = "Invalid command.";
                } else {
                    if (!groupNumToMembers.count(commandList[1])) {
                        response = "Group does not exist.";
                    } else {
                        bool isUserGroupOwner = (groupNumToMembers[commandList[1]][0].compare(userID) == 0);
                        if (isUserGroupOwner) {
                            if (!groupNumToRequests.count(commandList[1]) || groupNumToRequests[commandList[1]].size() == 0) {
                                response = "No group join requests available.";
                            } else {
                                bool requestForUserPresent = false;
                                for (string user : groupNumToRequests[commandList[1]]) {
                                    if (user.compare(commandList[2]) == 0) {
                                        requestForUserPresent = true;
                                        break;
                                    }
                                }
                                if (requestForUserPresent) {
                                    groupNumToMembers[commandList[1]].push_back(commandList[2]);
                                    vector<string> newRequests;
                                    for (string user : groupNumToRequests[commandList[1]]) {
                                        if (user.compare(commandList[2]) != 0) {
                                            newRequests.push_back(user);
                                        }
                                    }
                                    groupNumToRequests[commandList[1]] = newRequests;
                                    response = "User request accepted.";
                                } else {
                                    response = "User has not requested to join the group.";
                                }
                            }
                        } else {
                            response = "User is not group owner. Only group owner can accept requests.";
                        }
                    }
                }
            } else if (commandList[0].compare("list_groups") == 0) {
                if (commandList.size() != 1) {
                    response = "Invalid command.";
                } else {
                    if (groupNumToMembers.size() == 0) {
                        response = "No groups available.";
                    } else {
                        for (auto entry : groupNumToMembers) {
                            response += entry.first;
                            response += " ";
                        }
                    }
                }
            } else if (commandList[0].compare("upload_file") == 0) {
                string fileName = commandList[1];
                string groupID = commandList[2];
                if (!groupNumToMembers.count(groupID)) {
                    response = "Group does not exist.";
                } else {
                    vector<string> members = groupNumToMembers[groupID];
                    bool isUserPartOfGroup = false;
                    for (int i = 0; i < members.size(); i++) {
                        if (members[i].compare(userID) == 0) {
                            isUserPartOfGroup = true;
                            break;
                        }
                    }
                    if (isUserPartOfGroup) {
                        string shaCompleteFile = commandList[3];
                        cout << "Complete file sha " << shaCompleteFile << "\n";
                        groupToFiles[groupID].push_back(pair<string, string>(fileName, shaCompleteFile));
                        int chunkCount = stoi(commandList[4]);
                        cout << "Chunk count - " << chunkCount << "\n";
                        fileToChunkCount[fileName] = chunkCount;
                        unordered_map<int, string> chunkToHash;
                        for (int i = 0; i < chunkCount; i++) {
                            chunkToHash[i] = commandList[5 + i];
                            cout << "Chunk " << i << " " << commandList[5 + i] << "\n";
                            fileChunkToUsers[fileName][i].push_back(userID);
                        }
                        fileToChunkHash[fileName] = chunkToHash;
                        //fileToUsers[fileName].push_back(userID);
                        fileToUser[fileName] = userID;
                        response = "File uploaded successfully.";
                    } else {
                        response = "User not part of the group.";
                    }
                }
            } else if (commandList[0].compare("list_files") == 0) {
                if (commandList.size() != 2) {
                    response = "Invalid command.";
                } else {
                    if (!groupNumToMembers.count(commandList[1])) {
                        response = "Group does not exist.";
                    } else {
                        vector<string> members = groupNumToMembers[commandList[1]];
                        bool isUserPartOfGroup = false;
                        for (int i = 0; i < members.size(); i++) {
                            if (members[i].compare(userID) == 0) {
                                isUserPartOfGroup = true;
                                break;
                            }
                        }
                        if (!isUserPartOfGroup) {
                            response = "User not part of the group.";
                        } else {
                            response = "";
                            if (!groupToFiles.count(commandList[1]) || groupToFiles[commandList[1]].size() == 0) {
                                response = "No files in the group.";
                            } else {
                                for (pair<string, string> entry : groupToFiles[commandList[1]]) {
                                    response += entry.first;
                                    response += " ";
                                }
                            }
                        }
                    }
                }
            } else if (commandList[0].compare("download_file") == 0) {
                if (commandList.size() != 4) {
                    response = "Invalid command.";
                } else {
                    string groupID = commandList[1];
                    string fileName = commandList[2];
                    if (!groupNumToMembers.count(groupID)) {
                        response = "Group does not exist.";
                    } else {
                        vector<string> members = groupNumToMembers[commandList[1]];
                        bool isUserPartOfGroup = false;
                        for (int i = 0; i < members.size(); i++) {
                            if (members[i].compare(userID) == 0) {
                                isUserPartOfGroup = true;
                                break;
                            }
                        }
                        if (!isUserPartOfGroup) {
                            response = "User not part of the group.";
                        } else {
                            bool fileExists = false;
                            string completeFileHash = "";
                            for (pair<string, string> entry : groupToFiles[groupID]) {
                                if (fileName.compare(entry.first) == 0) {
                                    fileExists = true;
                                    completeFileHash = entry.second;
                                    break;
                                }
                            }
                            if (!fileExists) {
                                response = "File does not exist in the group.";
                            } else {
                                response = "";
                                response += completeFileHash;
                                response += " ";
                                int chunkCount = fileToChunkCount[fileName];
                                response += to_string(chunkCount);
                                response += " ";

                                unordered_map<int, vector<string>> chunkUserIDs;
                                unordered_map<int, vector<string>> chunkUserPorts;
                                for (int i = 0; i < chunkCount; i++) {
                                    vector<string> userList;
                                    vector<string> portList;
                                    for (int j = 0; j < fileChunkToUsers[fileName][i].size(); j++) {
                                        // send data of only logged in users
                                        string user = fileChunkToUsers[fileName][i][j];
                                        if (loggedInUsers[user]) {
                                            userList.push_back(user);
                                            portList.push_back(userToPort[user]);
                                        }
                                    }
                                    chunkUserIDs[i] = userList;
                                    chunkUserPorts[i] = portList;
                                }

                                for (int i = 0; i < chunkCount; i++) {
                                    response += fileToChunkHash[fileName][i];
                                    response += " ";
                                    response += to_string(chunkUserIDs[i].size());
                                    response += " ";
                                }
                                /*
                                int userCount = fileToUsers[fileName].size();
                                response += to_string(userCount);
                                response += " ";
                                for (int i = 0; i < userCount; i++) {
                                    response += fileToUsers[fileName][i];
                                    response += " ";
                                    response += userToPort[fileToUsers[fileName][i]];
                                    response += " ";
                                }
                                */
                                for (int i = 0; i < chunkCount; i++) {
                                    for (int j = 0; j < chunkUserIDs[i].size(); j++) {
                                        response += chunkUserIDs[i][j];
                                        response += " ";
                                        response += chunkUserPorts[i][j];
                                        response += " ";
                                    }
                                }
                                cout << "Response \n " << response << "\n";
                                cout << "Length " << response.length() << "\n";
                            }
                        }
                    }
                }
            } else if (commandList[0].compare("logout") == 0) {
                if (commandList.size() != 1) {
                    response = "Invalid command.";
                } else {
                    loggedInUsers[userID] = false;
                    userToPort.erase(userID);
                    userID = "";
                    response = "User logged out successfully.";
                }
            } else if (commandList[0].compare("show_downloads") == 0) {
                response = "Showing downloads.\n";
            } else if (commandList[0].compare("stop_share") == 0) {
                if (commandList.size() != 3) {
                    response = "Invalid command.";
                } else {
                    string groupID = commandList[1];
                    string fileName = commandList[2];
                    if (!groupNumToMembers.count(commandList[1])) {
                        response = "Group does not exist.";
                    } else {
                        vector<string> members = groupNumToMembers[groupID];
                        bool isUserPartOfGroup = false;
                        for (int i = 0; i < members.size(); i++) {
                            if (members[i].compare(userID) == 0) {
                                isUserPartOfGroup = true;
                                break;
                            }
                        }
                        if (isUserPartOfGroup) {
                            vector<pair<string, string>> files = groupToFiles[groupID];
                            bool isFilePresent = false;
                            for (pair<string, string> entry : files) {
                                if (entry.first.compare(fileName) == 0) {
                                    isFilePresent = true;
                                    break;
                                }
                            }
                            if (isFilePresent) {
                                if (fileToUser[fileName].compare(userID) == 0) {
                                    if (files.size() == 1) {
                                        // only 1 file shared
                                        groupToFiles.erase(groupID);
                                    } else {
                                        vector<pair<string, string>> newFiles;
                                        for (pair<string, string> entry : files) {
                                            if (entry.first.compare(fileName) != 0) {
                                                newFiles.push_back(pair<string, string>(entry.first, entry.second));
                                            }
                                        }
                                        groupToFiles[groupID] = newFiles;
                                    }
                                    fileToUser.erase(fileName);
                                    fileToChunkCount.erase(fileName);
                                    fileToChunkHash.erase(fileName);
                                    fileChunkToUsers.erase(fileName);
                                    response = "Stopped sharing the file.";
                                } else {
                                    response = "You have not shared this file.";
                                }
                            } else {
                                response = "File does not exist in group.";
                            }
                        } else {
                            response = "User not part of the group.";
                        }
                    }
                }
            }
        }

        ssize_t bytesSent = send(clientFD, response.c_str(), response.size(), 0);
        if (bytesSent == -1) {
            perror("[ERROR] Sending message failed.");
            break;
        }
        if (commandList[0].compare("quit") == 0) {
            break;
        }
    }

    int status = close(clientFD);
    if (status == -1) {
        perror("[ERROR] Closing socket failed.");
    }
}

void readInput() {
    string input;
    while (true) {
        cin >> input;
        if (input.compare("quit") == 0) {
            exit(0);
        }
    }
}

int main (int argc, char *argv[]) {
    int socketFD = socket(AF_INET, SOCK_STREAM, 0);
    if (socketFD == -1) {
        perror("[ERROR] Socket creation failed.");
        return 1;
    }

    string trackerInfoPath = argv[1];
    vector<string> trackerInfo;
    readFile(trackerInfoPath, trackerInfo);

    //cout << "Tracker info lines count - " << trackerInfo.size() << "\n";

    int trackerPort = stoi(trackerInfo[0].substr(trackerInfo[0].find(":") + 1));
    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(trackerPort);

    //cout << "Address family " << address.sin_family << '\n';
    //cout << "Address " << inet_ntoa(address.sin_addr) << '\n';
    cout << "Tracker started at port " << ntohs(address.sin_port) << '\n';

    int status;
    status = bind(socketFD, (sockaddr*) &address, sizeof(address));
    if (status == -1) {
        perror("[ERROR] Binding to socket failed.");
        return 1;
    }

    status = listen(socketFD, 10);
    if (status == -1) {
        perror("[ERROR] Listening on socket failed.");
        return 1;
    }

    thread inputThread(readInput);
    inputThread.detach();

    while (true) {
        cout << "Waiting for connections ..... \n";

        sockaddr_in clientAddress;
        int addrLen = sizeof(clientAddress);
        int clientFD = accept(socketFD, (sockaddr*) &clientAddress, (socklen_t*) &addrLen);
        if (clientFD == -1) {
            perror("[ERROR] Accepting socket connection failed.");
            return 1;
        }
        cout << "Client connected with I/P - " << inet_ntoa(clientAddress.sin_addr) << " port " << ntohs(clientAddress.sin_port) << "\n";
        thread clientThread(serveClient, clientFD);
        clientThread.detach();

    }

    status = close(socketFD);
    if (status == -1) {
        perror("[ERROR] Closing socket failed.");
        return 1;
    }

    return 0;
}