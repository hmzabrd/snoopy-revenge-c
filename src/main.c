/**
 * @file main.c
 * @brief Application entry point for Snoopy's Revenge (ECE ING3 C Project).
 */

#include "console.h"
#include "menu.h"

/**
 * @brief Initializes the Windows console environment and launches the main menu.
 * @return Exit status 0 on normal termination.
 */
int main(void)
{
    console_init();
    menu_run();
    console_shutdown();
    return 0;
}
