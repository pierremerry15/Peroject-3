#include "server.h"

#define DEFAULT_ROOM "Lobby"

// USE THESE LOCKS AND COUNTER TO SYNCHRONIZE
extern int numReaders;
extern pthread_mutex_t rw_lock;
extern pthread_mutex_t mutex;

extern struct node *head;

extern char *server_MOTD;

// NOTE: All thread-safety is handled in list.c and server.c.
//       This client handler performs no locking.

/*
 *Main thread for each client.  Receives all messages
 *and passes the data off to the correct function.  Receives
 *a pointer to the file descriptor for the socket the thread
 *should listen on
 */

char *trimwhitespace(char *str)
{
  char *end;

  // Trim leading space
  while(isspace((unsigned char)*str)) str++;

  if(*str == 0)
    return str;

  // Trim trailing space
  end = str + strlen(str) - 1;
  while(end > str && isspace((unsigned char)*end)) end--;

  end[1] = '\0';

  return str;
}

// Track usernames we've already sent to during a single message dispatch
int hasReceived(char list[][30], int count, const char *user) {
    for (int i = 0; i < count; i++) {
        if (strcmp(list[i], user) == 0)
            return 1;
    }
    return 0;
}


void *client_receive(void *ptr) {
   int client = *(int *) ptr;

   int received, i;
   char buffer[MAXBUFF], sbuffer[MAXBUFF];
   char tmpbuf[MAXBUFF];
   char cmd[MAXBUFF], username[20];
   char *arguments[80];

   send(client, server_MOTD, strlen(server_MOTD), 0);

   sprintf(username,"guest%d", client);

   head = insertFirstU(head, client, username);
   joinRoom(username, DEFAULT_ROOM);

   while (1) {
       
      if ((received = read(client , buffer, MAXBUFF)) != 0) {
      
            buffer[received] = '\0';
            strcpy(cmd, buffer);
            strcpy(sbuffer, buffer);

            arguments[0] = strtok(cmd, delimiters);

             i = 0;
             while (arguments[i] != NULL) {
                char *next = strtok(NULL, delimiters);

                if (arguments[i]) {
                    strncpy(arguments[i], trimwhitespace(arguments[i]), MAXBUFF - 1);
                    arguments[i][MAXBUFF - 1] = '\0';
                }

                arguments[++i] = next;
             }

            if (arguments[0] == NULL)
                 continue;

            if(strcmp(arguments[0], "create") == 0)
            {
               if (arguments[1])
                   createRoom(arguments[1]);

               sprintf(buffer, "\nchat>");
               send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "join") == 0)
            {
               if (arguments[1])
                   joinRoom(getUsernameBySocket(client), arguments[1]);

               sprintf(buffer, "\nchat>");
               send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "leave") == 0)
            {
               if (arguments[1])
                   leaveRoom(getUsernameBySocket(client), arguments[1]);

               sprintf(buffer, "\nchat>");
               send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "connect") == 0)
            {
               if (arguments[1])
                   connectUsers(getUsernameBySocket(client), arguments[1]);

               sprintf(buffer, "\nchat>");
               send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "disconnect") == 0)
            {             
               if (arguments[1])
                   disconnectUsers(getUsernameBySocket(client), arguments[1]);
                
               sprintf(buffer, "\nchat>");
               send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "rooms") == 0)
            {
                char out[MAXBUFF];
                listRooms(out);
                strcat(out, "\nchat>");
                send(client, out, strlen(out), 0);
            }
            else if (strcmp(arguments[0], "users") == 0)
            {
                char out[MAXBUFF];
                listAllUsers(head, out);
                strcat(out, "\nchat>");
                send(client, out, strlen(out), 0);
            }
            else if (strcmp(arguments[0], "login") == 0)
            {
               if (arguments[1])
                   renameUser(client, arguments[1]);

               sprintf(buffer, "\nchat>");
               send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "help") == 0 )
            {
                sprintf(buffer,
                    "login <username> - \"login with username\" \n"
                    "create <room> - \"create a room\" \n"
                    "join <room> - \"join a room\" \n"
                    "leave <room> - \"leave a room\" \n"
                    "users - \"list all users\" \n"
                    "rooms -  \"list all rooms\" \n"
                    "connect <user> - \"connect to user\" \n"
                    "exit - \"exit chat\" \n");
                send(client , buffer , strlen(buffer) , 0 );
            }
            else if(strcmp(arguments[0], "exit") == 0 ||
                    strcmp(arguments[0], "logout") == 0)
            {
                char *uname = getUsernameBySocket(client);

                removeUserFromAllRooms(uname);
                removeAllDMs(uname);
                deleteUser(&head, uname);

                close(client);
                return NULL;
            }
            else
            { 
                 char sender[30];
                 char safe_msg[MAXBUFF];
                 char sent[100][30];
                 int sentCount = 0;

                 strcpy(sender, getUsernameBySocket(client));

                 strncpy(safe_msg, sbuffer, MAXBUFF - 50);
                 safe_msg[MAXBUFF - 50] = '\0';

                 snprintf(tmpbuf, MAXBUFF, "\n::%s> %s\nchat>", sender, safe_msg);

                 room_t *r = room_head;
                 while (r) {
                     room_member_t *m = r->members;
                     while (m) {
                         struct node *u = findU(head, m->username);
                         if (u && !hasReceived(sent, sentCount, u->username)) {
                             send(u->socket, tmpbuf, strlen(tmpbuf), 0);
                             strcpy(sent[sentCount++], u->username);
                         }
                         m = m->next;
                     }
                     r = r->next;
                 }

                 dm_node_t *d = dm_head;
                 while (d) {
                     const char *partner =
                         strcmp(d->user1, sender) == 0 ? d->user2 :
                         strcmp(d->user2, sender) == 0 ? d->user1 :
                         NULL;

                     if (partner) {
                         struct node *u = findU(head, partner);
                         if (u && !hasReceived(sent, sentCount, u->username)) {
                             send(u->socket, tmpbuf, strlen(tmpbuf), 0);
                             strcpy(sent[sentCount++], u->username);
                         }
                     }
                     d = d->next;
                 }
            }
 
         memset(buffer, 0, sizeof(buffer));
      }
   }
   return NULL;
}