/* System Header Files */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <signal.h>
#include <sys/wait.h>
#include <netdb.h>
#include <ctype.h>
#include <pthread.h>

/* Local Header Files */
#include "list.h"

#define MAX_READERS 25
#define TRUE   1  
#define FALSE  0  
#define PORT 8888  
#define delimiters " "
#define max_clients  30
#define DEFAULT_ROOM "Lobby"
#define MAXBUFF   2096
#define BACKLOG 2 

// prototypes

int get_server_socket();
int start_server(int serv_socket, int backlog);
int accept_client(int serv_sock);
void sigintHandler(int sig_num);
void *client_receive(void *ptr);

/********************************************************************
 * Added struct definitions and prototypes needed for:
 * - Rooms
 * - Room membership
 * - Direct messaging connections
 ********************************************************************/

typedef struct room_member {
    char username[30];
    struct room_member *next;
} room_member_t;

typedef struct room {
    char roomname[30];
    room_member_t *members;
    struct room *next;
} room_t;

extern room_t *room_head;

typedef struct dm_node {
    char user1[30];
    char user2[30];
    struct dm_node *next;
} dm_node_t;

extern dm_node_t *dm_head;

room_t *createRoom(char *roomname);
int joinRoom(char *username, char *roomname);
int leaveRoom(char *username, char *roomname);
void removeUserFromAllRooms(char *username);
void listRooms(char *buffer);

int connectUsers(char *user1, char *user2);
int disconnectUsers(char *user1, char *user2);
void removeAllDMs(char *username);
int userConnectedTo(char *sender, char *receiver);

void listUsers(char *buffer);
char *getUsernameBySocket(int sock);
void renameUser(int sock, char *newname);

void sendToRoom(char *sender, char *roomname, char *message);
void sendToDMs(char *sender, char *message);
void sendToAll(char *sender, char *message);