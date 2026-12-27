import threading

# Held by whatever uses a USB port, so that only one operation does at a time.
USB_LOCK = threading.Lock()
