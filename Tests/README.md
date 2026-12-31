# PSXseecon regression tests

## GitHub Actions

GitHub runs **Windows regression tests** on pushes to `main` and branches under `ci/`, and when a pull request targeting `main` is opened, reopened, or receives new commits. The job builds **Production | x64**, runs GoogleTests, and runs the application integration tests against local PSX and SIOC test servers on the Windows runner. [Open the workflow runs](https://github.com/NWKaan/PSXseecon/actions/workflows/windows-regression.yml)

To run the checks manually, sign in with write access to the repository.

1. Open **Actions** and select **Windows regression tests**.
2. Click **Run workflow**, choose the branch you want to test, and click **Run workflow** again.
3. Open the new run and check that its branch and commit match what you want to test.

Open the **Production x64** job to see the result and log for each step. If a run fails, open the first failed step. The build log shows compiler and linker errors, and the test logs show the names and output of failing tests. [GitHub guide to workflow logs](https://docs.github.com/en/actions/how-tos/monitor-workflows/use-workflow-run-logs)

For a temporary runner or download failure, choose **Re-run jobs** and then **Re-run failed jobs** on the run page. This tests the same commit again. After fixing the code, push the new commit and check its run. [GitHub guide to re-running jobs](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/re-run-workflows-and-jobs)

## Run GoogleTests locally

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
