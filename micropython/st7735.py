# ==============================================================================
# 📱 ST7735 RGB565 COLOR TFT SPI GRAPHICS DRIVER FOR MICROPYTHON
# ==============================================================================
import time
import framebuf
from machine import Pin

# ST7735 Hardware Command Registers
SWRESET = 0x01
SLPOUT  = 0x11
NORON   = 0x13
INVOFF  = 0x20
INVON   = 0x21
DISPON  = 0x29
CASET   = 0x2A
RASET   = 0x2B
RAMWR   = 0x2C
MADCTL  = 0x36
COLMOD  = 0x3A

class ST7735:
    def __init__(self, spi, cs_pin, dc_pin, rst_pin, width=128, height=160, rotation=2):
        self.spi = spi
        self.cs = Pin(cs_pin, Pin.OUT, value=1)
        self.dc = Pin(dc_pin, Pin.OUT, value=1)
        self.rst = Pin(rst_pin, Pin.OUT, value=1) if rst_pin else None
        
        self.width = width
        self.height = height
        self.rotation = rotation
        
        # Buffer for zero-flicker block pixel rendering
        self._line_buf = bytearray(self.width * 2)
        
        self._reset()
        self._init_display()

    def _reset(self):
        if self.rst:
            self.rst.value(0)
            time.sleep_ms(50)
            self.rst.value(1)
            time.sleep_ms(150)

    def write_cmd(self, cmd):
        self.dc.value(0)
        self.cs.value(0)
        self.spi.write(bytes([cmd]))
        self.cs.value(1)

    def write_data(self, data):
        self.dc.value(1)
        self.cs.value(0)
        if isinstance(data, int):
            self.spi.write(bytes([data]))
        else:
            self.spi.write(data)
        self.cs.value(1)

    def _init_display(self):
        self.write_cmd(SWRESET)
        time.sleep_ms(150)
        
        self.write_cmd(SLPOUT)
        time.sleep_ms(255)
        
        # 16-bit RGB565 color format
        self.write_cmd(COLMOD)
        self.write_data(0x05)
        
        # Memory Data Access Control (Orientation / Rotation)
        self.write_cmd(MADCTL)
        if self.rotation == 0:
            self.write_data(0x00)
        elif self.rotation == 1:
            self.write_data(0x60)
        elif self.rotation == 2:
            self.write_data(0xC0) # Standard upright inversion
        elif self.rotation == 3:
            self.write_data(0xA0)
            
        self.write_cmd(NORON)
        time.sleep_ms(10)
        self.write_cmd(DISPON)
        time.sleep_ms(100)
        
        self.fill_screen(0x0000)

    def set_window(self, x0, y0, x1, y1):
        self.write_cmd(CASET)
        self.write_data(bytes([x0 >> 8, x0 & 0xFF, x1 >> 8, x1 & 0xFF]))
        self.write_cmd(RASET)
        self.write_data(bytes([y0 >> 8, y0 & 0xFF, y1 >> 8, y1 & 0xFF]))
        self.write_cmd(RAMWR)

    def draw_pixel(self, x, y, color):
        if 0 <= x < self.width and 0 <= y < self.height:
            self.set_window(x, y, x, y)
            self.write_data(bytes([color >> 8, color & 0xFF]))

    def fill_rect(self, x, y, w, h, color):
        if x < 0:
            w += x; x = 0
        if y < 0:
            h += y; y = 0
        if x + w > self.width:
            w = self.width - x
        if y + h > self.height:
            h = self.height - y
        if w <= 0 or h <= 0:
            return

        self.set_window(x, y, x + w - 1, y + h - 1)
        
        hi = color >> 8
        lo = color & 0xFF
        buf_size = min(w * 4, len(self._line_buf) // 2)
        chunk = bytearray([hi, lo] * buf_size)
        
        total_pixels = w * h
        self.dc.value(1)
        self.cs.value(0)
        while total_pixels > 0:
            if total_pixels >= buf_size:
                self.spi.write(chunk)
                total_pixels -= buf_size
            else:
                self.spi.write(bytearray([hi, lo] * total_pixels))
                total_pixels = 0
        self.cs.value(1)

    def fill_screen(self, color):
        self.fill_rect(0, 0, self.width, self.height, color)

    def draw_rect(self, x, y, w, h, color):
        self.fill_rect(x, y, w, 1, color)
        self.fill_rect(x, y + h - 1, w, 1, color)
        self.fill_rect(x, y, 1, h, color)
        self.fill_rect(x + w - 1, y, 1, h, color)

    def draw_line(self, x0, y0, x1, y1, color):
        dx = abs(x1 - x0)
        dy = abs(y1 - y0)
        sx = 1 if x0 < x1 else -1
        sy = 1 if y0 < y1 else -1
        err = dx - dy
        while True:
            self.draw_pixel(x0, y0, color)
            if x0 == x1 and y0 == y1:
                break
            e2 = 2 * err
            if e2 > -dy:
                err -= dy; x0 += sx
            if e2 < dx:
                err += dx; y0 += sy

    def fill_circle(self, x0, y0, r, color):
        x = 0
        y = r
        d = 3 - 2 * r
        while x <= y:
            self.fill_rect(x0 - y, y0 + x, 2 * y + 1, 1, color)
            self.fill_rect(x0 - y, y0 - x, 2 * y + 1, 1, color)
            self.fill_rect(x0 - x, y0 + y, 2 * x + 1, 1, color)
            self.fill_rect(x0 - x, y0 - y, 2 * x + 1, 1, color)
            if d < 0:
                d = d + 4 * x + 6
            else:
                d = d + 4 * (x - y) + 10
                y -= 1
            x += 1

    def draw_string_zero_flicker(self, text, x, y, fg_color, bg_color, size=1):
        """
        Zero-Flicker Character Rendering:
        Renders characters into an offline framebuffer and pushes both font foreground
        AND background pixels directly over SPI to overwrite existing digits seamlessly!
        """
        w = len(text) * 8 * size
        h = 8 * size
        if x + w > self.width:
            w = self.width - x
        if w <= 0 or h <= 0:
            return

        # Render monochrome glyphs into small 1bpp framebuffer
        fb_w = len(text) * 8
        fb_h = 8
        mono_buf = bytearray((fb_w // 8 + (1 if fb_w % 8 else 0)) * fb_h)
        fb = framebuf.FrameBuffer(mono_buf, fb_w, fb_h, framebuf.MONO_HLSB)
        fb.fill(0)
        fb.text(text, 0, 0, 1)

        # Map to scaled RGB565 window buffer
        out_buf = bytearray(w * h * 2)
        idx = 0
        fg_hi, fg_lo = fg_color >> 8, fg_color & 0xFF
        bg_hi, bg_lo = bg_color >> 8, bg_color & 0xFF

        for py in range(h):
            orig_y = py // size
            for px in range(w):
                orig_x = px // size
                pixel = fb.pixel(orig_x, orig_y)
                if pixel:
                    out_buf[idx] = fg_hi; out_buf[idx+1] = fg_lo
                else:
                    out_buf[idx] = bg_hi; out_buf[idx+1] = bg_lo
                idx += 2

        self.set_window(x, y, x + w - 1, y + h - 1)
        self.dc.value(1)
        self.cs.value(0)
        self.spi.write(out_buf)
        self.cs.value(1)
