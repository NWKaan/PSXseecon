# PSXseecon regression tests

Use Visual Studio with Desktop development with C++, the v145 toolset, and a Windows 10 SDK. From the repository root, install the x64 dependencies from the vcpkg manifest.

    vcpkg install --triplet x64-windows

Open PSXseecon.sln, restore the solution's NuGet packages, and build the PSXseecon.Tests project with Production | x64 selected. You can run the tests from Test Explorer or from a PowerShell prompt at the repository root.

    .\x64\Production\PSXseecon.Tests.exe
    .\x64\Production\PSXseecon.Tests.exe --gtest_filter=FromPsxClientTest.*

The automated tests use temporary files and loopback sockets.

## Application integration tests

Build PSXseecon in Production | x64 and run the integration suite from the repository root with Python 3.6 or newer on Windows.

    python .\Tests\test_app_integration.py -v

The suite starts PSXseecon.exe with a temporary configuration and local PSX and SIOC test servers. It checks startup, connection retries when either server starts late, an HDG encoder and display round trip, switch order during a burst of encoder steps, and shutdown from the window or either server. It also checks connection loss when a TCP socket closes or when a server keeps its socket open and stops responding. Idle servers that answer the connection checks stay connected. Keep localhost port 10747 free for the PSX test server. SIOC uses a dynamically assigned port.

## Live MCP encoder test

Start Aerowinx with its main network server listening on localhost port 10747, then build PSXseecon in Production | x64. Use a test situation with powered MCP displays. For SPD, make sure the speed readout is visible. For V/S, use an airborne situation with the selected MCP altitude well away from the aircraft's current altitude so altitude capture does not interrupt the test. The script changes the MCP selections and can engage V/S.

    python .\Tests\check_mcp_hdg_live.py --encoders SPD HDG VS ALT

Use `--burst` to send 40 fast clicks in one direction and 40 back for each selected encoder. The script checks the displayed value after each burst and uses the PSXseecon log to verify that the transmitted deltas were combined, stayed within the 16-click limit, and added up to the requested movement. For SPD you can run it with either an IAS or a Mach readout.

    python .\Tests\check_mcp_hdg_live.py --burst --encoders HDG SPD VS ALT

The script writes its test configuration and logs under Tests/build.
