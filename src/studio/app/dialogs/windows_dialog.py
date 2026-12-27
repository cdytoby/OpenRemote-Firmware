import subprocess


def show_windows_dialog(create, result_property):
    """Show a Windows common dialog in FRONT of the browser, and return the
    chosen path, or "".

    ShowDialog() with no owner parents the dialog to the calling thread's
    active window. That thread belongs to a PowerShell process started with
    CREATE_NO_WINDOW, which has no window at all, so Windows has nothing to
    place the dialog above and it opens behind the browser - the user has to
    minimise the browser to find a dialog they did not know was waiting.

    The owner is the browser's own window, found with GetForegroundWindow().
    A dialog owned by a real, already-visible window is drawn above it, which
    is what makes this reliable.

    An earlier attempt used a synthetic Form with TopMost set, and it did not
    work on real hardware. The likely reason is that a zero-opacity Form shown
    without a message pump is never properly realised as a top-level window, so
    TopMost had nothing to apply to. Owning to a window that genuinely exists
    avoids the whole question. That Form is kept only as a fallback for the
    case where there is no foreground window to borrow.
    """
    script = (
        "Add-Type -AssemblyName System.Windows.Forms; "
        "Add-Type -Namespace ORNative -Name Win -MemberDefinition '"
        "[DllImport(\"user32.dll\")] public static extern System.IntPtr GetForegroundWindow();"
        "'; "
        + create + " "
        "$fg=[ORNative.Win]::GetForegroundWindow(); "
        "if($fg -ne [System.IntPtr]::Zero){"
        "$owner=New-Object System.Windows.Forms.NativeWindow; "
        "$owner.AssignHandle($fg); "
        "$result=$dialog.ShowDialog($owner); "
        "$owner.ReleaseHandle();"
        "}else{"
        "$fallback=New-Object System.Windows.Forms.Form; "
        "$fallback.TopMost=$true; $fallback.ShowInTaskbar=$false; $fallback.Opacity=0; "
        "$fallback.Show(); $fallback.Activate(); "
        "$result=$dialog.ShowDialog($fallback); $fallback.Close();"
        "} "
        "if($result -eq [System.Windows.Forms.DialogResult]::OK){$dialog."
        + result_property + "}")
    return subprocess.check_output(
        ["powershell.exe", "-NoProfile", "-STA", "-Command", script],
        text=True, creationflags=subprocess.CREATE_NO_WINDOW).strip()
