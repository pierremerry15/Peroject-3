#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "list.h"

extern int numReaders;
extern pthread_mutex_t mutex;
extern pthread_mutex_t rw_lock;

/***********************
 * Reader/Writer locks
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
 * EXISTING FUNCTIONS
 * NOW THREAD-SAFE
 ***********************/


//insert link at the first location
struct node* insertFirstU(struct node *head, int socket, char *username) {

   writer_enter();

   if(findU(head,username) == NULL) {       
       struct node *link = (struct node*) malloc(sizeof(struct node));
       link->socket = socket;
       strcpy(link->username,username);
       link->next = head;
       head = link;
   }
   else {
       printf("Duplicate: %s\n", username);
   }

   writer_exit();
   return head;
}


//find a link with given user
struct node* findU(struct node *head, char* username) {

   reader_enter();

   struct node* current = head;

   if(head == NULL) {
      reader_exit();
      return NULL;
   }

   while(current != NULL && strcmp(current->username, username) != 0) {
      current = current->next;
   }

   reader_exit();
   return current;
}


/***********************
 * NEW FUNCTIONS — NOW THREAD SAFE
 ***********************/


// find a node by socket
struct node* findSocket(struct node *head, int socket) {

    reader_enter();

    struct node *current = head;
    while (current != NULL) {
        if (current->socket == socket) {
            reader_exit();
            return current;
        }
        current = current->next;
    }

    reader_exit();
    return NULL;
}


// delete a user by username
void deleteUser(struct node **head_ref, char *username) {

    writer_enter();

    struct node *temp = *head_ref, *prev = NULL;

    if (temp != NULL && strcmp(temp->username, username) == 0) {
        *head_ref = temp->next;
        free(temp);
        writer_exit();
        return;
    }

    while (temp != NULL && strcmp(temp->username, username) != 0) {
        prev = temp;
        temp = temp->next;
    }

    if (temp != NULL) {
        prev->next = temp->next;
        free(temp);
    }

    writer_exit();
}


// create a printable list of all users
void listAllUsers(struct node *head, char *buffer) {

    reader_enter();

    struct node *current = head;

    strcpy(buffer, "Users:\n");

    while (current != NULL) {
        strcat(buffer, " - ");
        strcat(buffer, current->username);
        strcat(buffer, "\n");
        current = current->next;
    }

    reader_exit();
}


// rename user by socket
void renameUserInList(struct node *head, int sock, char *newname) {

    writer_enter();

    struct node *current = head;

    while (current != NULL) {
        if (current->socket == sock) {
            strcpy(current->username, newname);
            break;
        }
        current = current->next;
    }

    writer_exit();
}