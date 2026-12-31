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

The suite starts PSXseecon.exe with a temporary configuration and local PSX and SIOC test servers. It checks startup, connection retries when either server starts late, an HDG encoder and display round trip, switch order during a burst of encoder steps, TCP connection loss on either side, and shutdown from the window or either server. Keep localhost port 10747 free for the PSX test server. SIOC uses a dynamically assigned port.

## Live MCP encoder test

Start Aerowinx with its main network server listening on localhost port 10747, then build PSXseecon in Production | x64. Use an airborne situation for the V/S test. The script simulates SIOC input and can engage V/S in the simulator session.

    python .\Tests\check_mcp_hdg_live.py --encoders SPD HDG VS ALT

The script writes its test configuration and logs under Tests/build.
