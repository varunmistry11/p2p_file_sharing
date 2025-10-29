## Peer to Peer Distributed File Sharing System

### Steps to run tracker
- `cd tracker`
- `g++ tracker.cpp -o tracker`
- `./tracker tracker_info.txt 1`

### Steps to run client
- `sudo apt-get install libssl-dev`
- `cd client`
- `g++ client.cpp -o client -lssl -lcrypto`
- `./client 127.0.0.1:8000 tracker_info.txt`

### Commands
1. Tracker:
- Run Tracker: `./tracker tracker_info.txt tracker_no`
- tracker_info.txt - Contains ip , port details of all the
- trackers Close Tracker: `quit`

2. Client:
- Run Client: `./client <IP>:<PORT> tracker_info.txt`
- tracker_info.txt - Contains ip, port details of all the trackers
- Create User Account: `create_user <user_id> <passwd>`
- Login: `login <user_id> <passwd>`
- Create Group: `create_group <group_id>`
- Join Group: `join_group <group_id>`
- Leave Group: `leave_group <group_id>`
- List pending join: `list_requests <group_id>`
- Accept Group Joining Request: `accept_request <group_id> <user_id>`
- List All Group In Network: `list_groups`
- List All sharable Files In Group: `list_files <group_id>`
- Upload File: `upload_file <file_path> <group_id>`
- Download File: `download_file <group_id> <file_name> <destination_path>`
- Logout: `logout`
- Show downloads: `show_downloads`
- Stop sharing: `stop_share <group_id> <file_name>`

### Assumptions
1. At Least one tracker will always be online.
2. Client needs to create an account (user_id and password) in order to be
part of the network.
3. Client can create any number of groups (group_id should be different) and
hence will be owner of those groups.
4. Client needs to be part of the group from which it wants to download the file

#### Tracker response format
upload response format
upload_file <fileName> <groupID> <completeFileSHA> <chunkCount> <SHAforEachChunk> ...

download response format
<completeFileSHA> <chunkCount> (<SHAforEachChunk> <userCountForEachChunk>) (<userID> <userPort>) ...