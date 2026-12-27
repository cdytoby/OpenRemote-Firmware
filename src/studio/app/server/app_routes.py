from app.environment import APP_VERSION
from app.usb.usb_ports import usb_ports


def ping(_request):
    return {"ok": True, "version": APP_VERSION}


def ports(_request):
    return {"ports": usb_ports()}


GET = {"/app/ping": ping, "/usb-ports": ports}
