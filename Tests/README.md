# PSXseecon regression tests

Use Visual Studio with Desktop development with C++, the v145 toolset, and a Windows 10 SDK. From the repository root, install the x64 dependencies from the vcpkg manifest.

    vcpkg install --triplet x64-windows

Open PSXseecon.sln, restore the solution's NuGet packages, and build the PSXseecon.Tests project with Development | x64 or Production | x64 selected. You can run the tests from Test Explorer or from a PowerShell prompt at the repository root.

    .\x64\Development\PSXseecon.Tests.exe
    .\x64\Production\PSXseecon.Tests.exe --gtest_filter=FromPsxClientTest.*

The automated tests use temporary files and loopback sockets.

## Live MCP encoder test

Start Aerowinx with its main network server listening on localhost port 10747, then build PSXseecon in Development | x64. Use an airborne situation for the V/S test. The script simulates SIOC input and can engage V/S in the simulator session.

    python .\Tests\check_mcp_hdg_live.py --encoders SPD HDG VS ALT

The script writes its test configuration and logs under Tests/build.
