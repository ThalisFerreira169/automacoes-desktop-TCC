#ifndef AUTOMATION_H
#define AUTOMATION_H

#include <windows.h>

typedef enum
{
    ACTION_CLICK = 0,
    ACTION_TYPE  = 1
} ActionType;

typedef struct
{
    ActionType type;
    int x;
    int y;
    char text[512];
    int delay;
} ActionItem;

#define MAX_ACTIONS 100

void AddAction(ActionItem item);
void DeleteAction(int index);
void MoveAction(int from, int to);
void SwapActions(int a, int b);
void ClearActions(void);
int  GetActionCount(void);
ActionItem* GetActions(void);

void RunAutomation(HWND hwnd);

#endif
