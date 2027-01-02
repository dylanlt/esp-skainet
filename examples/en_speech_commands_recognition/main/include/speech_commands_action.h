/* 
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#ifndef _SPEECH_COMMANDS_ACTION_H_
#define _SPEECH_COMMANDS_ACTION_H_

void led_Task(void *arg);

/** Number of rover phrases; command ids run from 0 to one less than this. */
int speech_command_count(void);

/** Lower-case phrase for the recogniser and the UDP datagram, or "unknown". */
const char *speech_command_phrase(int command_id);

void speech_commands_action(int command_id);

/** Text of the recognised phrase for the screen, or "Unknown command". */
const char *speech_command_text(int command_id);

/** Text of the reply shown on the screen for every command, or "Unknown command". */
const char *speech_command_reply(int command_id);

void wake_up_action(void);
#endif