import sys

with open('data/www/index.html', 'r') as f:
    html = f.read()

with open('qrcode.min.js', 'r') as f:
    qr_js = f.read()

target = '<script src="https://cdnjs.cloudflare.com/ajax/libs/qrcodejs/1.0.0/qrcode.min.js"></script>'
replacement = f'<script>\n{qr_js}\n</script>'

if target in html:
    html = html.replace(target, replacement)
    with open('data/www/index.html', 'w') as f:
        f.write(html)
    print("Inlined qrcode.js into index.html")
else:
    print("Target not found.")
