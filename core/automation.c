#include "automation.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

extern void clickMouse(int x, int y);
extern void rightClickMouse(int x, int y);
extern void moveMouse(int x, int y);
extern void type(const char* text);

static ActionItem g_actions[MAX_ACTIONS];
static int g_actionCount = 0;

void AddAction(ActionItem item)
{
    if (g_actionCount >= MAX_ACTIONS) return;
    g_actions[g_actionCount++] = item;
}

void DeleteAction(int index)
{
    if (index < 0 || index >= g_actionCount) return;
    for (int i = index; i < g_actionCount - 1; ++i)
        g_actions[i] = g_actions[i + 1];
    --g_actionCount;
}

void SwapActions(int a, int b)
{
    if (a < 0 || b < 0 || a >= g_actionCount || b >= g_actionCount) return;
    if (a == b) return;
    ActionItem tmp = g_actions[a];
    g_actions[a] = g_actions[b];
    g_actions[b] = tmp;
}

void MoveAction(int from, int to)
{
    if (from < 0 || from >= g_actionCount) return;
    if (to < 0) to = 0;
    if (to >= g_actionCount) to = g_actionCount - 1;
    if (from == to) return;

    ActionItem tmp = g_actions[from];
    if (from < to)
    {
        for (int i = from; i < to; ++i) g_actions[i] = g_actions[i + 1];
        g_actions[to] = tmp;
    }
    else
    {
        for (int i = from; i > to; --i) g_actions[i] = g_actions[i - 1];
        g_actions[to] = tmp;
    }
}

void ClearActions(void)
{
    g_actionCount = 0;
}

int GetActionCount(void)
{
    return g_actionCount;
}
ActionItem* GetActions(void)
{
    return g_actions;
}

void RunAutomation(HWND hwnd)
{
    (void)hwnd;
    for (int i = 0; i < g_actionCount; ++i)
    {
        ActionItem* a = &g_actions[i];
        if (a->type == ACTION_CLICK)
        {
            clickMouse(a->x, a->y);
        }
        else if (a->type == ACTION_TYPE)
        {
            type(a->text);
        }
        if (a->delay > 0) Sleep((DWORD)a->delay);
    }
}
