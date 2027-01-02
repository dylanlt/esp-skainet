# English Speech Commands Recognition



(See the [README.md](../README.md) file in the upper level 'examples' directory for more information about examples.)

## How to use this example


### Additional Hardware Required

\- A Speaker

### Configure, Build and Flash


##### set-target 

```
idf.py set-target esp32s3
```

##### configure

Select the default sdkconfig according to the development board module

For example:  

```
cp sdkconfig.defaults.esp32s3 sdkconfig
```

##### build&flash

Build the project and flash it to the board, then run the monitor tool to view the output via serial port:

```
idf.py -b 2000000 flash monitor 
```

(To exit the serial monitor, type ``Ctrl-]``.)

### Speech commands

The example recognises seven rover phrases with MultiNet 7, given to the model as plain text in
`main/speech_commands_action.c` (`commands[]`): `go forward`, `go back`, `move left`,
`move right`, `spin left`, `spin right`, `stop`. After "Hi ESP", each recognised phrase is
sent as `CMD <id> <phrase>` over UDP (id 0-6 in that order) and answered with a two-note tone;
the screen shows the phrase and "OK".

To change the phrases, edit the table: MultiNet 6 or newer converts the text to phonemes itself,
so no training is needed. Keep to everyday words; "strafe" was converted correctly but not
recognised when spoken. See the
[document](https://docs.espressif.com/projects/esp-sr/en/latest/esp32s3/speech_command_recognition/README.html)
for details.

```
// MultiNet 6 or newer; create the multinet handle before adding speech commands

    esp_mn_commands_alloc(multinet, model_data);
    esp_mn_commands_clear();                       // Clear commands that already exist
    esp_mn_commands_add(1, "turn on the light");   // add a command
    esp_mn_commands_update();                      // update commands
    multinet->print_active_speech_commands(model_data);     // print active commands
```
