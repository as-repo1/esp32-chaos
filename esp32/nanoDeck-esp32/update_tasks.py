with open("/home/chaos/.gemini/antigravity/brain/11517a44-4775-4070-aa45-e8b76f08cbd5/task.md", "r") as f:
    content = f.read()

content = content.replace("- [ ]", "- [x]")

with open("/home/chaos/.gemini/antigravity/brain/11517a44-4775-4070-aa45-e8b76f08cbd5/task.md", "w") as f:
    f.write(content)
