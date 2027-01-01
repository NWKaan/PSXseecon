# PSXseecon

PSXseecon connects Aerowinx Precision Simulator 10 (PSX) to OpenCockpits SIOC. It exchanges data with PSX over the Aerowinx Network Protocol and with the SIOC Server over IOCP, both using TCP/IP.

## Build and package

1. Open `PSXseecon.sln` in Visual Studio and build the **Production | x64** configuration. The project uses the dependencies listed in `vcpkg.json`.
2. Create a ZIP file containing the resulting `Start PSXseecon.exe` and `PSXseecon.exe`, both font files from `PSXseecon/assets/fonts/`, the [manual](PSXseecon/docs/PSXseecon_Manual.pdf), and the [EULA](PSXseecon/docs/EULA.pdf).
3. Keep the two executables, `awnxmcduS_101.TTF` and `awnxmcduL_101.TTF` in the same folder inside the ZIP. PSXseecon loads the fonts from beside its executable.

Extract the ZIP to a folder and run `Start PSXseecon.exe`. The launcher starts PSXseecon directly if the installed Microsoft Visual C++ x64 Runtime meets the build's minimum version. Otherwise, it offers to download and install the official Microsoft package. Windows may ask for administrator permission to install the runtime.

## Regression tests

Start the **Windows regression tests** workflow manually in GitHub Actions to run the Production x64 build and both test suites. See the [workflow guide](Tests/README.md#github-actions) for the controls and test results.

The GoogleTest regression suite is part of the `PSXseecon.Tests` project in `PSXseecon.sln`. Restore the solution's NuGet packages and build the test project in **Production | x64**. From a PowerShell prompt at the repository root, run the executable on its own for the full suite or use `--gtest_filter` to select one test. See the [test project README](Tests/README.md) for prerequisites.

```powershell
.\x64\Production\PSXseecon.Tests.exe --gtest_filter=CduIndicatorLightsTest.MapsEachOfTheFiveContactsToItsOwnSiocBit
```

## Configuration

You can configure PSXseecon further with a `PSXseecon.cfg` file. See the [manual](PSXseecon/docs/PSXseecon_Manual.pdf) for the available settings and instructions. The local configuration file is excluded from Git.

## Generate the SIOC variable list

Add `LIST_SIOC_VARS=1` to `PSXseecon.cfg` in the program's working directory and start PSXseecon. It writes `SIOC_variables_by_Qcode.txt` to that directory, shows a confirmation in the bottom status line for five seconds, and exits without connecting to PSX or SIOC. You can include the generated list in the installation ZIP.

Set `LIST_SIOC_VARS=0` or remove the setting to resume normal startup.
