//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"
#include <stdexcept>
#include <thread>

namespace nwk {
  using namespace::std::literals;

  constinit bool ControlVar::syncPhase_{ true };

  namespace {
    constexpr uint16_t lkPSXport{ 10'747 };
    constexpr UINT_PTR lkExitTimer{ 1 };
    constexpr auto lkExitSendTimeout{ 1'000ms };
    constexpr auto lkInitialValueWait{ 1s };
    constexpr auto lkSyncLimit{ 2s };

    constinit bool l_psxWritable{ false };
    constinit bool l_siocWritable{ false };
    constinit bool l_siocInicioStarted{ false };
    constinit std::atomic<bool> l_reading_ssifile{ false };

    const auto l_toSIOCPtr{ std::make_shared<ToSiocClient>() };
    const auto l_fromSIOCPtr{ std::make_shared<FromSiocClient>(l_toSIOCPtr) };
    const auto l_toPSXPtr{ std::make_shared<ToPSXClient>() };
    const auto l_fromPSXPtr{ std::make_shared<FromPSXClient>() };

    auto l_varpoolPtr{ std::make_unique<VarPool>() };

    enum class ExitReason {
      None, UserClose, SiocClose, PsxClose, PsxExit, SiocFin, SystemError, SiocListComplete
    };
    constexpr std::array lkExitNames{
      "", "E_USER_CLOSE", "E_IOCP_CLOSE", "E_PSX_CLOSE", "E_PSX_EXIT", "E_IOCP_FIN", "E_SYSTEM_ERROR", "E_SIOC_LIST_COMPLETE"
    };
    constinit std::atomic l_exitReason{ ExitReason::None };
    enum class ExitPhase { WaitingForWorkers, Draining, Finished };
    constinit ExitPhase l_exitPhase{ ExitPhase::WaitingForWorkers };
    constinit std::atomic<bool> l_startupFinished{ false };
    constinit std::atomic<bool> l_mainLoopFinished{ false };
    struct StartupResult {
      SiocParametersPtr parameters;
      std::exception_ptr error;
    };
    StartupResult l_startupResult;
    std::jthread l_startupThread;
    std::jthread l_mainLoopThread;

 
    SharedVarPtrVector l_infovars; // to be checked at 5Hz

    QcodeVector l_CduVar;

    auto lf_getVarptr(const Qcode q) -> SharedVarPtr {
      SharedVarPtr r{ nullptr };
      if (l_varpoolPtr) {
        r = (*l_varpoolPtr).getVarPtr(q);
      }
      return r;
    }

  } // namespace unnamed

  const RefToSharedVarPtrFunctionWithQcodePar ControlVar::varptrfie_{ &lf_getVarptr };
  const RefToSharedVarPtrFunctionWithQcodePar InfoVar::varptrfie_{ &lf_getVarptr };
  const RefToSharedVarPtrFunctionWithQcodePar FromSiocClient::varptrfie_{ &lf_getVarptr };
  const RefToSharedVarPtrFunctionWithQcodePar FromPSXClient::varptrfie_{ &lf_getVarptr };

  const std::shared_ptr<Client> InfoVar::tosiocptr_{ l_toSIOCPtr };
  const std::shared_ptr<Client> ControlVar::toPSXPtr_{ l_toPSXPtr };


  namespace {
    auto lf_exitRequested() noexcept -> bool {
      return l_exitReason.load() != ExitReason::None;
    }

    auto lf_requestExit(ExitReason reason) noexcept -> void {
      auto expected = ExitReason::None;
      if (l_exitReason.compare_exchange_strong(expected, reason)) {
        gf_postWindowsMessage(MSG_EXIT);
      }
    }

    auto lf_workerFinished(std::string_view name, std::atomic<bool>& finished, UINT message) noexcept -> void {
      gf_threadFinished(name);
      finished.store(true);
      gf_postWindowsMessage(message);
    }

    auto lf_waitForStop(std::stop_token stop, std::chrono::steady_clock::duration delay) -> bool {
      static std::mutex mutex;
      static std::condition_variable_any wake;
      if (!lf_exitRequested()) {
        std::unique_lock lock(mutex);
        wake.wait_for(lock, stop, delay, [] { return false; });
      }
      return lf_exitRequested() || stop.stop_requested();
    }

    auto lf_systemError(const std::exception& e) -> void {
      g_log.line(std::format("System Error: {}\n", e.what()));
      lf_requestExit(ExitReason::SystemError);
    }

    auto lf_initFromClients() -> void {
      if (auto const& registeredvarsPSX{ (*l_varpoolPtr).getInicioPsx() }; !registeredvarsPSX.empty()) {
        (*l_fromPSXPtr).initInicio(registeredvarsPSX);
        g_log.line(std::format("{} variables initialised in FromPSXClient", registeredvarsPSX.size()));
      }
      if (auto const& registeredvars{ (*l_varpoolPtr).getInicio() }; !registeredvars.empty()) {
        (*l_fromSIOCPtr).initInicio(registeredvars);
        g_log.line(std::format("{} variables initialised in FromSIOCClient", registeredvars.size()));
      }
    }

    auto lf_sync(std::stop_token stop) -> bool {
      if (lf_exitRequested() || stop.stop_requested()) {
        return false;
      }
      g_log.line("Synchronising PSX with SIOC variables ..."s);
      const auto now = std::chrono::steady_clock::now();
      const auto deadline = now + lkSyncLimit;
      auto readyAt = now + lkInitialValueWait;
      bool siocRegistrationSent = true;
      if (!l_varpoolPtr->getInicio().empty()) {
        const auto sentAt = l_toSIOCPtr->waitForInicioSent(stop, deadline);
        if (lf_exitRequested() || stop.stop_requested()) {
          return false;
        }
        siocRegistrationSent = sentAt && *sentAt <= deadline;
        readyAt = siocRegistrationSent ? (std::max)(readyAt, *sentAt + lkInitialValueWait) : deadline;
      }
      if (lf_waitForStop(stop, (std::min)(readyAt, deadline) - std::chrono::steady_clock::now())) {
        return false;
      }
      if (!siocRegistrationSent || readyAt > deadline) {
        g_log.line(std::format("Initial synchronisation deadline reached (SIOC registration sent: {}, SIOC updates buffered: {}, PSX updates buffered: {})",
            siocRegistrationSent, l_fromSIOCPtr->hasBufferedUpdates(), l_fromPSXPtr->hasBufferedUpdates()));
      }
      if (l_varpoolPtr->getInicio().contains(Qcode::Qh134) && !l_fromSIOCPtr->hasBufferedUpdate(Qcode::Qh134)) {
        g_log.line("Initial synchronisation: no value received for SIOC 1134 (Autobr)");
      }
      const auto& psxVars = l_varpoolPtr->getInicioPsx();
      if ((psxVars.contains(Qcode::Qh134) || psxVars.contains(Qcode::AutobrVirtual))
          && !l_fromPSXPtr->hasBufferedUpdate(Qcode::Qh134)) {
        g_log.line("Initial synchronisation: no value received for PSX Qh134 (Autobr)");
      }
      // IMPORTANT
      // flush SIOC first, because while flushing from PSX we need to re-send QH values immediately, 
      // otherwise we would miss the initial hardware value from SIOC, 
      // causing sending Qhxyz=0 followed by Qhxyz=1 in the same std::string....
      //
      (*l_fromSIOCPtr).flushBuffer();
      (*l_fromPSXPtr).flushBuffer();

      l_varpoolPtr.reset(); //  deletes managed object, is no longer needed, we are up and running ...
      ControlVar::syncPhase_ = false;
      return true;
    }

    auto lf_loop(std::stop_token stop) -> void {
      g_log.line("processing input from PSX and SIOC started"s);

      // BEGIN LOOP ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      uint32_t heartbeat = 0;
      while (!lf_waitForStop(stop, 50ms)) { // 20Hz
        const auto fiveHz{ (++heartbeat % 4) == 0 };
        (*l_fromPSXPtr).flushBuffer();

        // ugly trick:
        // a CDU code 39 (CLR) produced in (*l_fromSIOCPtr).flushBuffer() in the previous tick, has to
        // be followed by a -1 ( 1 tick later)
        // all CDU's might have typed CLR in the same tick ...
        while (!l_CduVar.empty()) {
          const auto q{ l_CduVar.back() };
          l_CduVar.pop_back();
          (*l_toPSXPtr).writeToBuffer(QcodeValueData(q, -1));
        }
        // end of trick

        (*l_fromSIOCPtr).flushBuffer();
        if (fiveHz) {
          std::ranges::for_each(std::as_const(l_infovars), [](auto const p) -> auto {(*p).check(); });
        }
        if (const auto rotary = gf_getIFRData()) { // only one rotary value per tick
          l_toPSXPtr->writeToBuffer(*rotary);
        }
        if (auto collection = gf_getDCVData()) {  // only one collection of rotary values per tick
          g_str[gf_qcodeIndex(collection->qcode)] = std::move(collection->val);
          l_toPSXPtr->writeToBuffer(collection->qcode);
        }
        (*l_toPSXPtr).flushBuffer();
        (*l_toSIOCPtr).flushBuffer();
        if (g_CfgCduScreen && fiveHz) {  //fiveHz added Sep 28, 2021
          g_gui.areThereCduChanges();
        }
      }
      // END LOOP ---------------------------------------------------------------------
      g_log.line("processing input from PSX and SIOC stopped"s);
    }

    auto lf_mainLoop_as_Thread(std::stop_token stop) noexcept -> void {
      const auto name = __func__;
      gf_threadStart(name);
      const auto finish = gsl::finally([name] { lf_workerFinished(name, l_mainLoopFinished, MSG_EXIT); });
      try {
        if (!lf_sync(stop) || lf_exitRequested()) {
          return;
        }
        for (auto q : l_fromPSXPtr->demandCodes()) {
          l_toPSXPtr->demandFor(q);
        }
        g_gui.clearMessage();
        if (g_CfgCduScreen) {
          g_gui.setCdu(true);
        }
        lf_loop(stop);
      } catch (const std::exception& e) {
        lf_systemError(e);
      }
    }

    const QcodeSet l_internalQhvars{
      Qcode::Qh13,  Qcode::Qh14,  Qcode::Qh32,  Qcode::Qh33, Qcode::Qh34,  Qcode::Qh35,  Qcode::Qh53,  Qcode::Qh54,
      Qcode::Qh76,  Qcode::Qh116, Qcode::Qh117, Qcode::Qh118, Qcode::Qh119, Qcode::Qh120, Qcode::Qh121, Qcode::Qh122,
      Qcode::Qh123, Qcode::Qh124, Qcode::Qh125, Qcode::Qh126, Qcode::Qh127, Qcode::Qh129, Qcode::Qh130, Qcode::Qh131,
      Qcode::Qh133, Qcode::Qh137, Qcode::Qh170, Qcode::Qh178, Qcode::Qh183, Qcode::Qh184, Qcode::Qh185, Qcode::Qh186,
      Qcode::Qh187, Qcode::Qh192, Qcode::Qh193, Qcode::Qh386, Qcode::Qh213,
      Qcode::Qh214, Qcode::Qh215, Qcode::Qh224, Qcode::Qh229, Qcode::Qh230, Qcode::Qh231, Qcode::Qh232, Qcode::Qh234,
      Qcode::Qh235, Qcode::Qh236, Qcode::Qh263, Qcode::Qh265, Qcode::Qh275, Qcode::Qh276, Qcode::Qh277, Qcode::Qh278,
      Qcode::Qh279, Qcode::Qh286, Qcode::Qh288, Qcode::Qh293, Qcode::Qh300, Qcode::Qh301, Qcode::Qh319, Qcode::Qh320,
      Qcode::Qh321, Qcode::Qh322, Qcode::Qh358, Qcode::Qh387, Qcode::Qh390, Qcode::Qh391, Qcode::Qh398, Qcode::Qh399,
      Qcode::Qh420, Qcode::Qh421, Qcode::Qh422, Qcode::Qh423, Qcode::Qh424
    };

    auto lf_remove_internalvars_other_then_Qs(QcodeSet& st) -> void {
      for (auto q : l_internalQhvars) {
        const auto it{ st.find(q) };
        if (it != st.end()) {
          st.erase(it);
        }
      };
    }

    auto lf_var(const Qcode q) -> std::string {
      return "Var "s + gf_Qcode2Str(q);
    }

    auto lf_update_to_whitelisted_vars(QcodeSet& st) -> void {
      QcodeSet res;
      for (auto q : g_whitelist_vars) {
        if (const auto it{ st.find(q) }; it != st.end()) {
          res.insert(q);
          g_log.line(lf_var(q) + " whitelisted"s);
        } else {
          g_log.line(lf_var(q) + " of your white list does not occur in CONFIG_FILE ..."s);
        }
      };
      st = res;
    }


    auto lf_remove_blacklisted_vars(QcodeSet& st) -> void {
      for (auto q : g_blacklist_vars) {
        if (const auto it{ st.find(q) }; it != st.end()) {
          st.erase(it);
          g_log.line(lf_var(q) + " blacklisted"s);
        } else {
          g_log.line(lf_var(q) + " of your black list does not occur in CONFIG_FILE ..."s);
        }
      }
    }

    auto lf_CollectConfigureAndDispatchVars(std::string const& ssifile) -> void {
      SsiFileReader ssi(Qcode::Qh0, static_cast<Qcode>(static_cast<uint32_t>(Qcode::QCODE_DUMMY_END) - 1));
      g_log.line("Reading file "s + ssifile);
      {
        l_reading_ssifile.store(true);
        const auto readFinished = gsl::finally([] { l_reading_ssifile.store(false); });
        if (!ssi.openFile(ssifile)) {
          throw UserErrorException(16, ssifile + " not found"s);
        }
        ssi.collectStaticVarNumbers();
      }
      QcodeSet vars_found_in_configfile = ssi.static_vars_;
      lf_remove_internalvars_other_then_Qs(vars_found_in_configfile);
      if (!g_whitelist_vars.empty()) {
        lf_update_to_whitelisted_vars(vars_found_in_configfile);
        if (vars_found_in_configfile.empty()) {
          g_log.line("The WHITELIST does not contain valid PSXseecon variable numbers!"s);
        } else if (!g_blacklist_vars.empty()) {
          g_log.line("You cannot have a WHITELIST and a BLACKLIST; the latter is ignored!"s);
        }
      } else if (!g_blacklist_vars.empty()) {
        lf_remove_blacklisted_vars(vars_found_in_configfile);
      }
      if (vars_found_in_configfile.empty()) {
        throw UserErrorException(1, "No variables found in "s + ssifile);
      }
      (*l_varpoolPtr).configurePool(vars_found_in_configfile);

      for (auto q : vars_found_in_configfile) {
        if (!(*l_varpoolPtr).getVarPtr(q)) {
          throw UserErrorException(2, lf_var(q) + " in your "s + ssifile + " is not a PSXseecon variable"s);
        }
      };

      (*l_varpoolPtr).preInitAllVars();

      // dispatch infovars that needs regular checking
      for (const auto q : vars_found_in_configfile) {
        if (const auto p{ (*l_varpoolPtr).getVarPtr(q) }; p) {
          if ((*p).isInfoVar() && (*p).needsCheck()) {
            l_infovars.push_back(p);
          }
        }
      }
    }

    auto lf_initVars(const std::string& configFile) -> void {
      lf_CollectConfigureAndDispatchVars(configFile);
      const auto numvars{ (*l_varpoolPtr).getNumberOfVars() };
      g_log.line(std::format("\n{} PSXseecon variable", numvars) + gf_Plural(numvars) + " detected:"s);
      g_log.writeStringList((*l_varpoolPtr).getVarNumbersForLog());
      g_log.line(std::format("\nNumber of infovars to be checked: {}", l_infovars.size()));
    }

    auto lf_connectToPSX() -> void {
      g_gui.line("connecting to PSX ..."s);
      if (!lf_exitRequested()) {
        (*l_toPSXPtr).connectToServer(g_gui.getMainWindow(), *g_CfgPSXHostAddress, lkPSXport,
                                      static_cast<unsigned int>(MSG_PSX_WINSOCK), l_fromPSXPtr);
      }
    }

    auto lf_connectToSIOC() -> void {
      g_gui.line("connecting to SIOC ..."s);
      if (!lf_exitRequested()) {
        (*l_toSIOCPtr).connectToServer(g_gui.getMainWindow(), (*g_siocparameters).hostaddress.value_,
                                       (*g_siocparameters).port.value_, static_cast<unsigned int>(MSG_IOCP_WINSOCK), l_fromSIOCPtr);
      }
    }

    auto lf_startUp_as_Thread(std::stop_token stop) noexcept -> void {
      const auto name = __func__;
      gf_threadStart(name);
      const auto finish = gsl::finally([name] { lf_workerFinished(name, l_startupFinished, MSG_STARTUP_FINISHED); });
      try {
        if (lf_exitRequested() || stop.stop_requested()) {
          return;
        }
#ifdef LIST_SIOC_VARS
        (*l_varpoolPtr).generateSIOCVarsList();
        lf_requestExit(ExitReason::SiocListComplete);
#else
        auto parameters = gf_determineSiocParameters(stop);
        if (lf_exitRequested() || stop.stop_requested()) {
          return;
        }
        if (!parameters) {
          throw std::runtime_error("Missing SIOC parameters");
        }
        g_log.line("\nSIOC parameters\n"s + parameters->toString());
        g_log.line("\nPSX parameters"s);
        g_log.line(" PSX_HOSTADDRESS="s + *g_CfgPSXHostAddress);
        g_log.line(std::format(" PSX_port={}", lkPSXport));
        lf_initVars(parameters->configfile.value_);
        if (lf_exitRequested() || stop.stop_requested()) {
          return;
        }
        lf_initFromClients();
        l_startupResult.parameters = std::move(parameters);
#endif
      } catch (const std::exception&) {
        l_startupResult.error = std::current_exception();
      }
    }

    auto lf_finishStartup() -> void {
      if (lf_exitRequested() || !l_startupThread.joinable() || !l_startupFinished.load()) {
        return;
      }
      l_startupThread.join();
      try {
        if (l_startupResult.error) {
          std::rethrow_exception(l_startupResult.error);
        }
        g_siocparameters = std::move(l_startupResult.parameters);
        g_gui.setNumberOfPSXseeconVars(l_varpoolPtr->getNumberOfVars());
        g_gui.clearMessage();
        lf_connectToSIOC();
        lf_connectToPSX();
      } catch (const UserErrorException& e) {
        g_gui.error(e.what());
      } catch (const std::exception& e) {
        lf_systemError(e);
      }
    }

    auto lf_startMainLoopIfReady() -> void {
      if (!lf_exitRequested() && g_siocparameters && !l_mainLoopThread.joinable() && l_psxWritable && l_siocWritable) {
        l_mainLoopThread = std::jthread(lf_mainLoop_as_Thread);
      }
    }

    auto lf_clientWritable(ToTCPIPClient& client, bool& writable) -> void {
      writable = true;
      client.retrySendPending();
    }

    auto lf_registerSioc() -> void {
      if (l_siocInicioStarted || !g_siocparameters || lf_exitRequested()) {
        return;
      }
      l_siocInicioStarted = true;
      const auto& registered = l_varpoolPtr->getInicio();
      if (!registered.empty()) {
        l_toSIOCPtr->sendInicio(registered);
        g_log.line(std::format("Sent or queued registration for {} SIOC variables", registered.size()));
      }
    }

    auto lf_handle_WINSOCK_IOCP_param(const int32_t winsock_param) -> void {
      switch (winsock_param) {
      case FD_CONNECT:
        g_log.line("SIOC connected"s);
        g_gui.setSIOCStatus(true);
        break;

      case FD_WRITE:
        lf_clientWritable(*l_toSIOCPtr, l_siocWritable);
        lf_registerSioc();
        lf_startMainLoopIfReady();
        break;

      case FD_READ:    // Winsock ready for read
        if (!lf_exitRequested()) {
          l_toSIOCPtr->receive();
        }
        break;

      case FD_CLOSE:
        (*l_toSIOCPtr).stopSending();
        l_siocWritable = false;
        g_gui.setSIOCStatus(false);
        throw SIOC_FD_CLOSE_Exception();
        break;

      default:
        throw std::runtime_error(std::string(__func__));
        break;
      }
    }

    auto lf_handle_WINSOCK_PSX_param(const int32_t winsock_param) -> void {
      switch (winsock_param) {
      case FD_CONNECT:
        g_log.line("PSX connected"s);
        g_gui.setPSXStatus(true);
        break;

      case FD_WRITE:
        lf_clientWritable(*l_toPSXPtr, l_psxWritable);
        lf_startMainLoopIfReady();
        break;

      case FD_READ:    // Winsock ready for read
        if (!lf_exitRequested()) {
          l_toPSXPtr->receive();
        }
        break;

      case FD_CLOSE:
        (*l_toPSXPtr).stopSending();
        l_psxWritable = false;
        g_gui.setPSXStatus(false);
        throw PSX_FD_CLOSE_Exception();
        break;

      default:
        throw std::runtime_error(std::string(__func__));
        break;
      }
    }

    auto lf_retryConnection(ToTCPIPClient& client, bool& writable, const UserErrorException& cause, void (*connectToServer)()) -> void {
      writable = false;
      client.stopSending();
      g_log.line(std::string{cause.what()} + "\n");
      if (lf_exitRequested()) {
        return;
      }
      try {
        connectToServer();
      } catch (const std::exception& e) {
        lf_systemError(e);
      }
    }

    auto lf_MSG_IOCP_WINSOCK(const LPARAM lParam) -> void {
      try {
        const auto event = WSAGETSELECTEVENT(lParam);
        if (l_toSIOCPtr->shouldHandleEvent(event, WSAGETASYNCERROR(lParam))) {
          lf_handle_WINSOCK_IOCP_param(event);
        }
      } catch (const UserErrorException& e) {
        lf_retryConnection(*l_toSIOCPtr, l_siocWritable, e, lf_connectToSIOC);
      } catch (const SIOC_FD_CLOSE_Exception& e) {
        UNREFERENCED_PARAMETER(e);
        lf_requestExit(ExitReason::SiocClose);
      } catch (const FinReceivedException& e) {
        UNREFERENCED_PARAMETER(e);
        l_toSIOCPtr->stopSending();
        l_siocWritable = false;
        lf_requestExit(ExitReason::SiocFin);
      } catch (const std::exception& e) {
        lf_systemError(e);
      }
    }

    auto lf_MSG_PSX_WINSOCK(const LPARAM lParam) -> void {
      try {
        const auto event = WSAGETSELECTEVENT(lParam);
        if (l_toPSXPtr->shouldHandleEvent(event, WSAGETASYNCERROR(lParam))) {
          lf_handle_WINSOCK_PSX_param(event);
        }
      } catch (const UserErrorException& e) {
        lf_retryConnection(*l_toPSXPtr, l_psxWritable, e, lf_connectToPSX);
      } catch (const PSX_FD_CLOSE_Exception& e) {
        UNREFERENCED_PARAMETER(e);
        lf_requestExit(ExitReason::PsxClose);
      } catch (const ExitPSXReceivedException& e) {
        UNREFERENCED_PARAMETER(e);
        l_toPSXPtr->stopSending();
        l_psxWritable = false;
        lf_requestExit(ExitReason::PsxExit);
      } catch (const std::exception& e) {
        lf_systemError(e);
      }
    }

    auto lf_joinWorkers() -> void {
      if (l_startupThread.joinable()) {
        l_startupThread.join();
      }
      if (l_mainLoopThread.joinable()) {
        l_mainLoopThread.join();
      }
    }

    auto lf_sendExit(ToTCPIPClient& client, std::string_view peer, bool sendExit) -> void {
      if (sendExit) {
        try {
          g_log.line(std::format("Disconnecting from {} ...", peer));
          client.exit();
          return;
        } catch (const std::exception& e) {
          g_log.line(std::format("Exception while trying to exit {}: {}", peer, e.what()));
        }
      }
      client.stopSending();
    }

    auto lf_hasPendingExit() -> bool {
      return l_toPSXPtr->hasPendingSend() || l_toSIOCPtr->hasPendingSend();
    }

    auto lf_finishExit(HWND window) -> void {
      l_exitPhase = ExitPhase::Finished;
      KillTimer(window, lkExitTimer);
      l_toPSXPtr->stopSending();
      l_toSIOCPtr->stopSending();
      try {
        if (g_CfgCduScreen) {
          g_gui.setCdu(false);
        }
        gf_MSG_EXIT();
      } catch (const std::exception& e) {
        lf_systemError(e);
      }
      PostQuitMessage(0);
    }

    auto lf_finishExitIfDrained(HWND window) -> void {
      if (l_exitPhase == ExitPhase::Draining && !lf_hasPendingExit()) {
        lf_finishExit(window);
      }
    }

    auto lf_handleExit(HWND window) -> void {
      const auto reason = l_exitReason.load();
      if (reason == ExitReason::None || l_exitPhase != ExitPhase::WaitingForWorkers) {
        return;
      }
      l_startupThread.request_stop();
      l_mainLoopThread.request_stop();
      if ((l_startupThread.joinable() && !l_startupFinished.load())
          || (l_mainLoopThread.joinable() && !l_mainLoopFinished.load())) {
        return; // worker completion advances shutdown
      }
      lf_joinWorkers();
      l_exitPhase = ExitPhase::Draining;
      g_log.line(std::format("Exiting: {}", lkExitNames.at(static_cast<size_t>(reason))));
      lf_sendExit(*l_toPSXPtr, "PSX", l_psxWritable
          && reason != ExitReason::PsxClose && reason != ExitReason::PsxExit);
      lf_sendExit(*l_toSIOCPtr, "SIOC", l_siocWritable
          && reason != ExitReason::SiocClose && reason != ExitReason::SiocFin);
      if (!lf_hasPendingExit()) {
        lf_finishExit(window);
      } else if (SetTimer(window, lkExitTimer, static_cast<UINT>(lkExitSendTimeout.count()), nullptr) == 0) {
        g_log.line("Could not start the timer for pending exit messages");
        lf_finishExit(window);
      }
    }

    auto CALLBACK lf_messageHandler(HWND hWnd, const UINT message, const WPARAM wParam, const LPARAM lParam) -> LRESULT {
      switch (message) {
      case MSG_START:
        if (!lf_exitRequested() && !l_startupThread.joinable() && !l_startupFinished.load()) {
          try {
            l_startupThread = std::jthread(lf_startUp_as_Thread);
          } catch (const std::exception& e) {
            lf_systemError(e);
          }
        }
        break;

      case MSG_STARTUP_FINISHED:
        lf_finishStartup();
        lf_handleExit(hWnd);
        break;

      case MSG_IOCP_WINSOCK:
        lf_MSG_IOCP_WINSOCK(lParam);
        lf_finishExitIfDrained(hWnd);
        break;

      case MSG_PSX_WINSOCK:
        lf_MSG_PSX_WINSOCK(lParam);
        lf_finishExitIfDrained(hWnd);
        break;

      case WM_CLOSE:
        if (lf_exitRequested()) {
          break;
        }
        if (l_reading_ssifile.load()) {
          g_gui.line("Cannot close now, wait till result of reading .ssi file ..."s);
        } else {
          g_log.line("");
          GuiBase::userClosedApp();
          lf_requestExit(ExitReason::UserClose);
        }
        break;

      case WM_DESTROY:
        lf_requestExit(ExitReason::UserClose);
        PostQuitMessage(0);
        break;

      case MSG_EXIT:
        lf_handleExit(hWnd);
        break;

      case WM_TIMER:
        if (wParam == lkExitTimer && l_exitPhase == ExitPhase::Draining) {
          if (lf_hasPendingExit()) {
            g_log.line("Timed out sending pending exit messages");
          }
          lf_finishExit(hWnd);
        }
        break;

      case WM_PAINT:
        PAINTSTRUCT ps;
        g_gui.paintWindow(BeginPaint(hWnd, &ps));
        EndPaint(hWnd, &ps);
        break;

      default:
        return DefWindowProc(hWnd, message, wParam, lParam);
      }
      return static_cast<LRESULT>(0);
    }
  }  // namespace unnamed


  auto gf_setPSXTfcExternal(const bool on) -> void {
    (*l_toPSXPtr).writeToBuffer(QcodeValueData(Qcode::Qi201, on ? 1 : 0));  // set TfcMode external or not
  }

  auto gf_sendCDUClearDelayed(const Qcode var) -> void {
    l_CduVar.push_back(var);
  }

  auto gf_isInternalQhvar(const Qcode var) -> bool {
    return (l_internalQhvars.find(var) != l_internalQhvars.end());
  }

  namespace {
    [[nodiscard]] auto lf_cduConfigured() -> bool {
      TxtFileReader cfg;
      if (!cfg.openFile(gkProductNameCfgPath)) {
        return false;
      }
      return cfg.findArgIntAsBool("CDU_L") == "1" ||
             cfg.findArgIntAsBool("CDU_C") == "1" ||
             cfg.findArgIntAsBool("CDU_R") == "1";
    }

    [[nodiscard]] auto lf_executableDirectory() -> std::filesystem::path {
      std::wstring filename(32768, L'\0');
      const DWORD length = GetModuleFileNameW(nullptr, filename.data(), static_cast<DWORD>(filename.size()));
      if (length == 0 || static_cast<size_t>(length) >= filename.size()) {
        throw std::runtime_error("Cannot determine PSXseecon.exe directory");
      }
      filename.resize(length);
      return std::filesystem::path(filename).parent_path();
    }

    class CduFonts {
    public:
      explicit CduFonts(const std::filesystem::path& directory)
        : small_(directory / L"awnxmcduS_101.TTF"),
          large_(directory / L"awnxmcduL_101.TTF") {
        if (AddFontResourceExW(small_.c_str(), FR_PRIVATE, nullptr) == 0) {
          throw std::runtime_error("Cannot load awnxmcduS_101.TTF next to PSXseecon.exe");
        }
        g_log.line("CDU font loaded: awnxmcduS_101.TTF");

        if (AddFontResourceExW(large_.c_str(), FR_PRIVATE, nullptr) == 0) {
          removeFont(small_, "awnxmcduS_101.TTF");
          throw std::runtime_error("Cannot load awnxmcduL_101.TTF next to PSXseecon.exe");
        }
        g_log.line("CDU font loaded: awnxmcduL_101.TTF");
      }

      CduFonts(const CduFonts&) = delete;
      auto operator=(const CduFonts&) -> CduFonts& = delete;

      ~CduFonts() {
        removeFont(large_, "awnxmcduL_101.TTF");
        removeFont(small_, "awnxmcduS_101.TTF");
      }

    private:
      static auto removeFont(const std::filesystem::path& file, const char* name) -> void {
        if (RemoveFontResourceExW(file.c_str(), FR_PRIVATE, nullptr) != 0) {
          g_log.line(std::format("CDU font removed: {}", name));
        } else {
          g_log.line(std::format("Cannot remove CDU font: {}", name));
        }
      }

      std::filesystem::path small_;
      std::filesystem::path large_;
    };
  }

  extern "C" int32_t APIENTRY _tWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPTSTR lpCmdLine, int32_t nCmdShow) {
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);
    UNREFERENCED_PARAMETER(nCmdShow);
    gf_openLog();

    std::optional<CduFonts> fonts;
    try {
      if (lf_cduConfigured()) {
        fonts.emplace(lf_executableDirectory());
      }
      gf_initReadCfg();
      gf_getCfgData();
    } catch (const std::exception& e) {
      g_log.line(e.what());
      MessageBoxA(nullptr, e.what(), "PSXseecon", MB_OK | MB_ICONERROR);
      return 1;
    }

    const auto result = gf_winMain(hInstance, lf_messageHandler);
    // The window can also be destroyed without going through MSG_EXIT.
    l_startupThread.request_stop();
    l_mainLoopThread.request_stop();
    lf_joinWorkers();
    fonts.reset();
    g_log.line(gf_UTCDateTime());
    g_log.closeFile();
    return result;
  }
}

