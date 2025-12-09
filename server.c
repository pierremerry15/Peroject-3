#include "server.h"

int chat_serv_sock_fd; //server socket

int numReaders = 0; 
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;  
pthread_mutex_t rw_lock = PTHREAD_MUTEX_INITIALIZER;  

char const *server_MOTD = "Thanks for connecting to the BisonChat Server.\n\nchat>";

struct node *head = NULL;

room_t *room_head = NULL;
dm_node_t *dm_head = NULL;

/***********************
 * Synchronization helpers
 ***********************/
void reader_enter() {
    pthread_mutex_lock(&mutex);
    numReaders++;
    if (numReaders == 1)
        pthread_mutex_lock(&rw_lock);
    pthread_mutex_unlock(&mutex);
}

void reader_exit() {
    pthread_mutex_lock(&mutex);
    numReaders--;
    if (numReaders == 0)
        pthread_mutex_unlock(&rw_lock);
    pthread_mutex_unlock(&mutex);
}

void writer_enter() {
    pthread_mutex_lock(&rw_lock);
}

void writer_exit() {
    pthread_mutex_unlock(&rw_lock);
}

/***********************
 * ROOM FUNCTIONS
 ***********************/
room_t *createRoom(char *roomname) {

    writer_enter();

    room_t *curr = room_head;
    while (curr != NULL) {
        if (strcmp(curr->roomname, roomname) == 0) {
            writer_exit();
            return curr;
        }
        curr = curr->next;
    }

    room_t *newroom = malloc(sizeof(room_t));
    if (!newroom) { writer_exit(); return NULL; }

    strcpy(newroom->roomname, roomname);
    newroom->members = NULL;
    newroom->next = room_head;
    room_head = newroom;

    writer_exit();
    return newroom;
}

int joinRoom(char *username, char *roomname) {

    writer_enter();

    room_t *room = createRoom(roomname);

    room_member_t *m = room->members;
    while (m != NULL) {
        if (strcmp(m->username, username) == 0) {
            writer_exit();
            return 1;
        }
        m = m->next;
    }

    room_member_t *newm = malloc(sizeof(room_member_t));
    if (!newm) { writer_exit(); return 0; }

    strcpy(newm->username, username);
    newm->next = room->members;
    room->members = newm;

    writer_exit();
    return 1;
}

int leaveRoom(char *username, char *roomname) {

    writer_enter();

    room_t *room = room_head;
    while (room != NULL) {
        if (strcmp(room->roomname, roomname) == 0)
            break;
        room = room->next;
    }
    if (!room) {
        writer_exit();
        return 0;
    }

    room_member_t *curr = room->members;
    room_member_t *prev = NULL;

    while (curr != NULL) {
        if (strcmp(curr->username, username) == 0) {
            if (prev == NULL)
                room->members = curr->next;
            else
                prev->next = curr->next;
            free(curr);
            writer_exit();
            return 1;
        }
        prev = curr;
        curr = curr->next;
    }

    writer_exit();
    return 0;
}

void removeUserFromAllRooms(char *username) {

    writer_enter();

    room_t *r = room_head;
    while (r != NULL) {
        room_t *next = r->next;
        leaveRoom(username, r->roomname);
        r = next;
    }

    writer_exit();
}

void listRooms(char *buffer) {

    reader_enter();

    strcpy(buffer, "Rooms:\n");
    room_t *curr = room_head;
    while (curr != NULL) {
        strcat(buffer, " - ");
        strcat(buffer, curr->roomname);
        strcat(buffer, "\n");
        curr = curr->next;
    }

    reader_exit();
}

/***********************
 * DM FUNCTIONS
 ***********************/
int connectUsers(char *user1, char *user2) {

    writer_enter();

    dm_node_t *c = dm_head;
    while (c) {
        if ((strcmp(c->user1, user1) == 0 && strcmp(c->user2, user2) == 0) ||
            (strcmp(c->user1, user2) == 0 && strcmp(c->user2, user1) == 0)) {
            writer_exit();
            return 1;
        }
        c = c->next;
    }

    dm_node_t *n = malloc(sizeof(dm_node_t));
    if (!n) { writer_exit(); return 0; }

    strcpy(n->user1, user1);
    strcpy(n->user2, user2);
    n->next = dm_head;
    dm_head = n;

    writer_exit();
    return 1;
}

int disconnectUsers(char *user1, char *user2) {

    writer_enter();

    dm_node_t *c = dm_head;
    dm_node_t *p = NULL;

    while (c) {
        if ((strcmp(c->user1, user1) == 0 && strcmp(c->user2, user2) == 0) ||
            (strcmp(c->user1, user2) == 0 && strcmp(c->user2, user1) == 0)) {

            if (p == NULL)
                dm_head = c->next;
            else
                p->next = c->next;

            free(c);
            writer_exit();
            return 1;
        }
        p = c;
        c = c->next;
    }

    writer_exit();
    return 0;
}

void removeAllDMs(char *username) {

    writer_enter();

    dm_node_t *c = dm_head;
    dm_node_t *prev = NULL;

    while (c) {
        if (strcmp(c->user1, username) == 0 || strcmp(c->user2, username) == 0) {
            dm_node_t *del = c;

            if (prev == NULL)
                dm_head = c->next;
            else
                prev->next = c->next;

            c = c->next;
            free(del);
        }
        else {
            prev = c;
            c = c->next;
        }
    }

    writer_exit();
}

int userConnectedTo(char *sender, char *receiver) {

    reader_enter();

    dm_node_t *c = dm_head;
    while (c) {
        if ((strcmp(c->user1, sender) == 0 && strcmp(c->user2, receiver) == 0) ||
            (strcmp(c->user1, receiver) == 0 && strcmp(c->user2, sender) == 0)) {
            reader_exit();
            return 1;
        }
        c = c->next;
    }

    reader_exit();
    return 0;
}

/***********************
 * USER HELPERS
 ***********************/
char *getUsernameBySocket(int sock) {

    reader_enter();

    struct node *u = head;
    while (u) {
        if (u->socket == sock) {
            reader_exit();
            return u->username;
        }
        u = u->next;
    }

    reader_exit();
    return NULL;
}

void renameUser(int sock, char *newname) {

    writer_enter();

    char oldname[30];
    char *oldptr = getUsernameBySocket(sock);
    if (!oldptr) {
        writer_exit();
        return;
    }
    strcpy(oldname, oldptr);

    renameUserInList(head, sock, newname);

    room_t *r = room_head;
    while (r) {
        room_member_t *m = r->members;
        while (m) {
            if (strcmp(m->username, oldname) == 0)
                strcpy(m->username, newname);
            m = m->next;
        }
        r = r->next;
    }

    dm_node_t *d = dm_head;
    while (d) {
        if (strcmp(d->user1, oldname) == 0)
            strcpy(d->user1, newname);
        if (strcmp(d->user2, oldname) == 0)
            strcpy(d->user2, newname);
        d = d->next;
    }

    writer_exit();
}

/***********************
 * SELECTIVE SENDING
 ***********************/
void sendToAll(char *sender, char *message) {

    reader_enter();

    struct node *u = head;
    while (u) {
        send(u->socket, message, strlen(message), 0);
        u = u->next;
    }

    reader_exit();
}

void sendToRoom(char *sender, char *roomname, char *message) {

    reader_enter();

    room_t *r = room_head;
    while (r) {
        if (strcmp(r->roomname, roomname) == 0)
            break;
        r = r->next;
    }

    if (!r) {
        reader_exit();
        return;
    }

    room_member_t *m = r->members;

    while (m) {
        struct node *u = findU(head, m->username);
        if (u)
            send(u->socket, message, strlen(message), 0);
        m = m->next;
    }

    reader_exit();
}

void sendToDMs(char *sender, char *message) {

    reader_enter();

    dm_node_t *d = dm_head;
    while (d) {
        if (strcmp(d->user1, sender) == 0) {
            struct node *u = findU(head, d->user2);
            if (u) send(u->socket, message, strlen(message), 0);
        }
        if (strcmp(d->user2, sender) == 0) {
            struct node *u = findU(head, d->user1);
            if (u) send(u->socket, message, strlen(message), 0);
        }
        d = d->next;
    }

    reader_exit();
}

/***********************
 * SERVER STARTUP
 ***********************/
int main(int argc, char **argv) {

   signal(SIGINT, sigintHandler);
    
   createRoom(DEFAULT_ROOM);

   chat_serv_sock_fd = get_server_socket();

   if(start_server(chat_serv_sock_fd, BACKLOG) == -1) {
      printf("start server error\n");
      exit(1);
   }
   
   printf("Server Launched! Listening on PORT: %d\n", PORT);
    
   while(1) {
      int new_client = accept_client(chat_serv_sock_fd);
      if(new_client != -1) {
         pthread_t new_client_thread;
         pthread_create(&new_client_thread, NULL, client_receive, (void *)&new_client);
      }
   }

   close(chat_serv_sock_fd);
}

/***********************
 * SOCKET FUNCTIONS
 ***********************/
int get_server_socket() {
    int opt = TRUE;   
    int master_socket;
    struct sockaddr_in address; 
    
    if( (master_socket = socket(AF_INET , SOCK_STREAM , 0)) == 0) {   
        perror("socket failed");   
        exit(EXIT_FAILURE);   
    }   
     
    if( setsockopt(master_socket, SOL_SOCKET, SO_REUSEADDR, 
                   (char *)&opt, sizeof(opt)) < 0 ) {   
        perror("setsockopt");   
        exit(EXIT_FAILURE);   
    }   
     
    address.sin_family = AF_INET;   
    address.sin_addr.s_addr = INADDR_ANY;   
    address.sin_port = htons(PORT);   
    
    if (bind(master_socket, (struct sockaddr *)&address, 
             sizeof(address))<0) {   
        perror("bind failed");   
        exit(EXIT_FAILURE);   
    }   

   return master_socket;
}

int start_server(int serv_socket, int backlog) {
   int status = 0;
   if ((status = listen(serv_socket, backlog)) == -1) {
      printf("socket listen error\n");
   }
   return status;
}

int accept_client(int serv_sock) {
   int reply_sock_fd = -1;
   socklen_t sin_size = sizeof(struct sockaddr_storage);
   struct sockaddr_storage client_addr;

   if ((reply_sock_fd = accept(serv_sock,
                               (struct sockaddr *)&client_addr,
                               &sin_size)) == -1) {
      printf("socket accept error\n");
   }
   return reply_sock_fd;
}

/***********************
 * SHUTDOWN HANDLER
 ***********************/
void sigintHandler(int sig_num) {
   printf("Error:Forced Exit.\n");

   printf("--------CLOSING ACTIVE USERS--------\n");

   writer_enter();

   struct node *u = head;
   while (u) {
       close(u->socket);
       u = u->next;
   }

   while (head) {
       struct node *tmp = head;
       head = head->next;
       free(tmp);
   }

   while (room_head) {
       room_t *r = room_head;
       room_head = room_head->next;

       room_member_t *m = r->members;
       while (m) {
           room_member_t *tmpm = m;
           m = m->next;
           free(tmpm);
       }
       free(r);
   }

   while (dm_head) {
       dm_node_t *tmp = dm_head;
       dm_head = dm_head->next;
       free(tmp);
   }

   writer_exit();

   close(chat_serv_sock_fd);
   exit(0);
}