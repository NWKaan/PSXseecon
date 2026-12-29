using System;
using System.Runtime.InteropServices;
using System.Security.Cryptography.X509Certificates;

[assembly: DefaultDllImportSearchPaths(DllImportSearchPath.System32)]

internal static class Authenticode
{
    // WINTRUST_ACTION_GENERIC_VERIFY_V2 checks the file and its Authenticode certificate chain.
    private static readonly Guid VerifyAction = new Guid("00AAC56B-CD44-11D0-8CC2-00C04FC295EE");

    internal static bool IsSignedByMicrosoft(string path)
    {
        var file = new FileInfo
        {
            Size = Marshal.SizeOf(typeof(FileInfo)),
            Path = Marshal.StringToHGlobalUni(path)
        };
        var trust = new TrustData
        {
            Size = Marshal.SizeOf(typeof(TrustData)),
            UiChoice = 2,              // WTD_UI_NONE
            UnionChoice = 1,           // WTD_CHOICE_FILE
            StateAction = 1,           // WTD_STATEACTION_VERIFY
            ProviderFlags = 0x80       // WTD_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT
        };
        Guid action = VerifyAction;
        try
        {
            trust.File = Marshal.AllocHGlobal(file.Size);
            Marshal.StructureToPtr(file, trust.File, false);
            if (WinVerifyTrust(new IntPtr(-1), ref action, ref trust) != 0)
                return false;

            IntPtr provider = WTHelperProvDataFromStateData(trust.State);
            IntPtr signer = provider == IntPtr.Zero
                ? IntPtr.Zero : WTHelperGetProvSignerFromChain(provider, 0, false, 0);
            IntPtr certificate = signer == IntPtr.Zero
                ? IntPtr.Zero : WTHelperGetProvCertFromChain(signer, 0);
            if (certificate == IntPtr.Zero)
                return false;

            var entry = (ProviderCertificate)Marshal.PtrToStructure(certificate, typeof(ProviderCertificate));
            using (var publisher = new X509Certificate2(entry.Certificate))
                return publisher.GetNameInfo(X509NameType.SimpleName, false) == "Microsoft Corporation";
        }
        finally
        {
            if (trust.State != IntPtr.Zero)
            {
                trust.StateAction = 2;  // WTD_STATEACTION_CLOSE
                WinVerifyTrust(new IntPtr(-1), ref action, ref trust);
            }
            Marshal.FreeHGlobal(trust.File);
            Marshal.FreeHGlobal(file.Path);
        }
    }

    [DllImport("wintrust.dll", ExactSpelling = true)]
    private static extern int WinVerifyTrust(IntPtr window, ref Guid action, ref TrustData data);

    [DllImport("wintrust.dll", ExactSpelling = true)]
    private static extern IntPtr WTHelperProvDataFromStateData(IntPtr state);

    [DllImport("wintrust.dll", ExactSpelling = true)]
    private static extern IntPtr WTHelperGetProvSignerFromChain(IntPtr provider, uint index, bool counterSigner, uint counterSignerIndex);

    [DllImport("wintrust.dll", ExactSpelling = true)]
    private static extern IntPtr WTHelperGetProvCertFromChain(IntPtr signer, uint index);

    [StructLayout(LayoutKind.Sequential)]
    private struct FileInfo
    {
        internal int Size;
        internal IntPtr Path;
        internal IntPtr File;
        internal IntPtr KnownSubject;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct TrustData
    {
        internal int Size;
        internal IntPtr PolicyCallbackData;
        internal IntPtr SipClientData;
        internal uint UiChoice;
        internal uint RevocationChecks;
        internal uint UnionChoice;
        internal IntPtr File;
        internal uint StateAction;
        internal IntPtr State;
        internal IntPtr UrlReference;
        internal uint ProviderFlags;
        internal uint UiContext;
        internal IntPtr SignatureSettings;
    }

    // The certificate context is the first field after cbStruct in CRYPT_PROVIDER_CERT.
    [StructLayout(LayoutKind.Sequential)]
    private struct ProviderCertificate
    {
        internal uint Size;
        internal IntPtr Certificate;
    }
}
