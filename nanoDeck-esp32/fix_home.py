import sys

with open('src/main.cpp', 'r') as f:
    content = f.read()

target = '''                case NavState::HOME:
                    DisplayManager::onHomeButton(ev);
                    break;'''

replacement = '''                case NavState::HOME:
                    if (ev.type == ButtonEvent::RIGHT_SINGLE) {
                        DisplayManager::setDrawerSelection(0);
                        navigateTo(NavState::DRAWER);
                    } else {
                        DisplayManager::onHomeButton(ev);
                    }
                    break;'''

if target in content:
    content = content.replace(target, replacement)
    with open('src/main.cpp', 'w') as f:
        f.write(content)
    print("Fixed HOME routing")
else:
    print("Target not found")
