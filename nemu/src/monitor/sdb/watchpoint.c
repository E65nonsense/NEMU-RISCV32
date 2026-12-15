/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include "sdb.h"

#define NR_WP 32

typedef struct watchpoint {
  int NO;
  word_t old_val;
  char* expr;
  struct watchpoint *next;
  /* TODO: Add more members if necessary */

} WP;

static WP wp_pool[NR_WP] = {};
static WP head_senti, free_senti;
static WP* head = &head_senti;
static WP* free_ = &free_senti;

void init_wp_pool() {
  int i;
  for (i = 0; i < NR_WP; i ++) {
    wp_pool[i].NO = i;
    wp_pool[i].expr = NULL;
    wp_pool[i].old_val = 0;
    wp_pool[i].next = (i == NR_WP - 1 ? NULL : &wp_pool[i + 1]);
  }

  head->NO = 0;
  head->next = NULL;
  free_->NO = NR_WP;
  free_->next = wp_pool;
}

/* TODO: Implement the functionality of watchpoint */

bool new_wp(char* args) {
  // printf("begin to new a socket for it...\n");
  bool flag = true;
  word_t init_val = expr(args, &flag);
  if (flag == false) {
    printf("Fail to create watchpoints: illegal expression.\n");
    return false;
  }
  if (free_->NO == 0) {
    printf("Fail to create watchpoint: no free ones.\n");
    return false;
  }
  WP* temp = free_->next;
  free_->next = temp->next;
  char* local_expr = (char*)calloc(128, sizeof(char));
  strcpy(local_expr, args);
  temp->expr = local_expr;
  temp->old_val = init_val;
  WP* it;
  // printf("get a socket.\n");
  for (it = head; it->next != NULL; it = it->next) {}
  it->next = temp;
  temp->next = NULL;
  (head->NO)++;
  (free_->NO)--;
  printf("Created watchpoint %d.\n", temp->NO);
  return true;
}

bool free_wp(int no) {
  WP* prev = head;
  WP* it = head->next;
  while (it != NULL) {
    if (it->NO == no) {
      // temp = it;
      prev->next = it->next;
      break;
    }
    prev = prev->next;
    it = it->next;
  }
  if (it == NULL) {
    printf("Watchpoint %d does not exist.\n", no);
    return false;
  }
  // WP* iterator = free_->next;
  // WP* previous = free_;
  // while (iterator != NULL) {
  //   if (it->NO > iterator->NO && it)
  // }
  printf("Deleted watchpoint %d.\n", it->NO);
  ///////////////////////////////////////////
  // I love Xi Jingwen! Meow! Meow! 🐶💗🐱 //
  ///////////////////////////////////////////
  it->next = free_->next;
  free(it->expr);
  it->expr = NULL;
  free_->next = it;
  (head->NO)--;
  (free_->NO)++;
  return true;
}

bool check_watchpoints() {
  // printf ("[wp] checking...\n");
  // true:  unchanged
  // false: changed
  int flag = 0;
  bool success = true;
  WP* it = head->next;
  for (; it != NULL; it = it->next) {
    success = true;
    word_t new_val = expr(it->expr, &success);
    if (success == false) {
      printf("Illegal expression.\n");
      continue;
    }
    if (new_val != it->old_val) {
      flag = 1;
      printf("Watchpoint %d: %s\n", it->NO, it->expr);
      printf("Old value = 0x%08x\n", it->old_val);
      printf("New value = 0x%08x\n", new_val);
      it->old_val = new_val;
    }
  }
  if (flag == 1) return false;
  return true;
}

void show_info_watchpoints() {
  printf("Num\tType\t\tDisp\tEnb\tAddress\t\tWhat\n");
  for (WP* it = head->next; it != NULL; it = it->next) {
    printf("%d\twatchpoint\t\t\t\t\t%s\n", it->NO, it->expr);
  }
}
