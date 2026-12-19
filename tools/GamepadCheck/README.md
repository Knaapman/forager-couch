# Controller check

1. Connect both controllers and open **ControllerCheck.exe** before starting Forager.
2. Move each stick and press each button on one controller at a time. Only one panel should respond. Test the other controller the same way.
3. Hold **Back + Start** on either pad for 1.5 seconds to exit. You can also use Esc or the window close button.

The bottom row shows all four Windows XInput slots. **Idle** means the device has reported no changes for 12 seconds. **Disconnected** means a device was previously present. **Extra** means a third or fourth slot is active. Disconnect unused pads and check for duplicate virtual controllers if two panels respond together.

Slot numbers identify Windows devices. Steam Input can assign them differently inside Forager. This standalone tool only reads the system XInput 1.3 library. It does not configure controllers or send vibration.

## Rebuild and verify

Run **Build.cmd** on Windows with the x86 .NET Framework 4 compiler installed. To test without a window or hardware, run the following from this folder in Command Prompt.

```cmd
start /wait "" ControllerCheck.exe --self-test
echo %ERRORLEVEL%
```

Exit code 0 means the simulated slot, disconnect, idle and exit checks passed. The test writes `preview.png` beside the executable and replaces an existing preview.
