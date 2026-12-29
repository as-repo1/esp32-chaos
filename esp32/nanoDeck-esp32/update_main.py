with open("src/main.cpp", "r") as f:
    content = f.read()

header_include = '#include "apps/apps_productivity.h"\n#include "apps/apps_tools.h"'
new_header_include = '#include "apps/apps_productivity.h"\n#include "apps/apps_tools.h"\n#include "apps/apps_fun.h"'

if header_include in content:
    content = content.replace(header_include, new_header_include)

apps_instantiation = '''static AppMacros      appMacros;
static AppQuotes      appQuotes;
static AppGPIO        appGPIO;
static AppReader      appReader;

static AppBase* g_apps[] = {
    &appClock, &appWeather, &appGraph, &appNetwork, &appSysstat, &appSettings,
    &appPomodoro, &appTasks, &appAlarm,
    &appMedia, &appVisualizer, &appMacros, &appQuotes, &appGPIO, &appReader
};'''

new_apps_instantiation = '''static AppMacros      appMacros;
static AppQuotes      appQuotes;
static AppGPIO        appGPIO;
static AppReader      appReader;
static AppPet         appPet;
static AppGame        appGame;

static AppBase* g_apps[] = {
    &appClock, &appWeather, &appGraph, &appNetwork, &appSysstat, &appSettings,
    &appPomodoro, &appTasks, &appAlarm,
    &appMedia, &appVisualizer, &appMacros, &appQuotes, &appGPIO, &appReader,
    &appPet, &appGame
};'''

if apps_instantiation in content:
    content = content.replace(apps_instantiation, new_apps_instantiation)
else:
    print("Could not find apps_instantiation!")

with open("src/main.cpp", "w") as f:
    f.write(content)
