#ifndef DESK_STATION_H
#define DESK_STATION_H
#define ROOT "/var/upgrade/desk-mobile/"
#define STYLEPATH ROOT "face"
#define ALARMPATH ROOT "daily"
#define STATIONFILE ROOT "station-%02d"
#define INDEX "/tmp/desk-stations"
#define COMMAND "/tmp/desk-request"
#define ADDRESS "/tmp/desk-address"
#define PINFILE ROOT "pair"
#define COUNT 20
#define BELL 20
#define W 288
#define H 32
struct station_file {
 char name[49],url[384];
 unsigned char mask[W*H/2];
};
#endif
