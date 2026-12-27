import time

from studio.usb.remote_connection import RemoteConnection


def with_diagnosis(error, port, uptime_before):
    return RuntimeError(str(error) + "  [diagnostic: " + diagnose_remote(port, uptime_before) + "]")


def diagnose_remote(port, uptime_before):
    """Re-pings the remote after a failed transfer and summarises its state.

    Studio holds the only serial port during a transfer, so a crash on the
    remote is otherwise invisible. Reading resetReason/uptime immediately
    afterwards distinguishes "the remote rebooted mid-copy" from "the remote
    stayed up and the link or SD write failed".

    Pass uptime_before (the uptimeSec from the handshake that opened the
    transfer) whenever it is known. Guessing from uptime alone declared a
    reboot for any remote that had been running under a minute, so a transfer
    refused instantly on a freshly booted remote reported "remote REBOOTED
    mid-transfer" - the exact false lead this diagnostic exists to prevent.
    An uptime that only went up is proof it never restarted.
    """
    try:
        time.sleep(1.5)
        with RemoteConnection(port, handshake_timeout=20) as remote:
            hello = remote.hello
        return describe_state(hello, uptime_before)
    except Exception as error:
        return f"remote did not answer a follow-up ping ({str(error)[:60]})"


def describe_state(hello, uptime_before):
    reason = str(hello.get("resetReason", "?"))
    uptime = int(hello.get("uptimeSec", 0) or 0)
    if uptime_before is not None:
        rebooted = uptime < int(uptime_before)
    else:
        rebooted = uptime < 60 and reason not in ("software (esp_restart)", "external reset pin")
    if rebooted:
        detail = f"remote REBOOTED mid-transfer (reset: {reason}, up {uptime}s)"
    else:
        detail = (f"remote stayed up (reset: {reason}, up {uptime}s, heap {hello.get('heapFree', '?')}, "
                  f"psram {hello.get('psramFree', '?')})")
    # Firmware 2.85+ counts bytes the UART driver dropped. A non-zero
    # count means data was lost on the wire, not a crash or an SD fault.
    overflows = hello.get("uartRxOverflows")
    if overflows is not None:
        detail += f", {overflows} UART receive overflow(s)"
    return detail
