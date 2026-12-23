// Settings: the rows and values the browser shows as its Settings list.
// Changes are kept until set_save() (START); B leaves without saving.
#ifndef SETTINGS_H
#define SETTINGS_H
void set_open(void);                     // reads the values in use
int  set_count(void);
int  set_head(int i);                    // a section label, not a setting
const char *set_name(int i);
void set_value(int i, char *out, int *on);
int  set_change(int i, int d);           // d -1 / 1: left / right; 0: A
int  set_section(int i, int d);          // L / R
void set_save(void);
#endif
