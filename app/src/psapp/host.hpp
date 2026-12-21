// SPDX-License-Identifier: GPL-3.0-only
// Everything the app does to the host, on one worker thread so the frame loop never waits:
//   - the host's control socket on 127.0.0.1:47995 (src/control/control_server.hpp): STATUS, PAIRINGS,
//     DEVICES and STREAMS every two seconds, PIN and CANCELPIN for a pending pairing, RENAME and UNPAIR for a paired
//     device, ENDSTREAM to end one device's stream, QUIT to stop it, REPORT to have it offer the diagnostic report on the network (a title may not
//     listen there itself), WEBLOGIN for the web page's login (web.hpp; the password never goes to a log);
//   - starting the host: its ELF sent to the ELF loader on 127.0.0.1:9021;
//   - /data/prosperosunshine/sunshine.conf (conf.hpp) and the Payload Manager's autoload list
//     (autoload.hpp).
// The screen reads a Snapshot each frame and queues requests; results come back as a message.
#pragma once

#include "app/psapp/autoload.hpp"
#include "app/psapp/conf.hpp"
#include "app/psapp/data_location.hpp"
#include "app/psapp/haptics.hpp"
#include "app/psapp/diag.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace psapp
{

constexpr const char *kDataDir = "/data/prosperosunshine";
constexpr const char *kConfPath = "/data/prosperosunshine/sunshine.conf";
constexpr const char *kHostElf = "/data/prosperosunshine/prospero_sunshine.elf";
constexpr const char *kStatePath = "/data/prosperosunshine/sunshine_state.json";
constexpr const char *kBundledElf = "/app0/payloads/prospero_sunshine.elf";
constexpr const char *kHostDiagPath = "/data/prosperosunshine/host_diag.log";
// The host's last run, or the lines before the newest once the file reached 1 MiB.
constexpr const char *kHostDiagOlderPath = "/data/prosperosunshine/host_diag.log.1";
constexpr const char *kHostLogPath = "/data/prosperosunshine/sunshine.log";
constexpr const char *kReportPath = "/data/prosperosunshine/diagnostics.txt";
constexpr std::uint16_t kControlPort = 47995;
constexpr std::uint16_t kLoaderPort = 9021;
constexpr std::uint16_t kStreamPort = 47989;
constexpr std::uint16_t kReportPort = 47996;

struct Pairing
{
    std::string id;
    std::string name;
    std::string address;
};

struct Snapshot
{
    // The host, from the last poll.
    bool polled = false;      // at least one poll finished
    bool running = false;     // the control socket answered
    bool streaming = false;   // STATUS running=1
    std::string app;          // STATUS app=
    bool client_known = false; // the host reports client= (newer hosts); then empty means nobody
    std::string client;       // STATUS client= and address=
    std::string client_address;
    bool control_lan = false; // STATUS lan=1: the control socket answers the LAN (control_lan), the home page warns
    std::vector<Pairing> pairings;
    std::string poll_error;   // set when the socket is there but did not answer properly
    bool devices_known = false;       // the running host answered DEVICES (an older one does not)
    std::vector<diag::Device> devices;
    bool streams_known = false;       // the running host answered STREAMS (an older one does not)
    std::vector<diag::Stream> streams; // who streams now
    bool web_known = false;           // the running host answered WEBLOGIN (an older one does not)
    std::string web_user;             // the stored login's user, also while the page is off; empty: no login
    bool web_enabled = false;         // the page is on
    bool web_switchable = false;      // the host keeps the login while the page is off (ON, OFF, FORGET)
    // Where the host's data lives (issue 89): DATALOCATION, polled while the host runs.
    data_location::Report data;       // known = false while the host is stopped or an older one doesn't answer
    bool data_held = false;           // STATUS data=held: the host waits for its data folder and does not stream
    haptics::Block haptic_block;      // HAPTICS: whether the haptic channel is blocked (issue 91), and why
    std::string data_pointer;         // the pointer file as read: "none", the folder, or "invalid: <why>"
    // How this title reaches sunshine.conf: "the console's folder", "directly" or "through the host".
    std::string data_access;
    bool data_pointer_read = false;   // the pointer file was read at least once
    // Files.
    bool files_read = false;
    Values config;            // the keys of option_specs()
    bool config_read = false; // config is the file's (no file: all defaults); false after a failed read (no /data, no host)
    std::string config_error; // reading failed (a missing file is fine)
    // local/prospero-sunshine is in autoload.txt; unknown until the files are read, and while only a host could read the list
    // and none answered.
    autoload::BootStart boot_start = autoload::BootStart::unknown;
    bool manager_autoload = false;   // AUTOLOAD_ENABLED=1 in pldmgr_config.txt (true when unreadable)
    bool manager_present = false;    // /data/pldmgr exists
    long long host_elf_size = -1;    // /data/prosperosunshine/prospero_sunshine.elf
    std::vector<std::string> paired; // named_devices in sunshine_state.json
    std::string address;             // the console's IPv4 address, for Moonlight
    bool bundled_elf = false;        // the app carries one
    // Diagnostics.
    std::uint32_t firmware = 0;      // the console's, from the title or else from the host's file
    diag::Notice notice;             // the home page's line about firmware and capture
    std::uint64_t report_serial = 0; // grows with every new report; Host::report() has the text
    bool report_served = false;      // the host offers the report on the network
    // The request being worked on ("" when idle), and the outcome of the last one.
    std::string busy;
    std::string message;
    bool message_ok = true;
    std::uint64_t message_serial = 0; // grows with every new message
    std::uint64_t paired_serial = 0;  // grows with every successful PIN
};

class Host
{
  public:
    Host();
    ~Host();

    void start(); // starts the worker thread
    Snapshot snapshot();

    // Requests; each is queued and done in order on the worker.
    void submit_pin(const std::string &id, const std::string &pin, const std::string &name);
    void deny_pairing(const std::string &id, const std::string &name); // name: for the message
    void rename_device(const std::string &id, const std::string &name);
    void remove_device(const std::string &id, const std::string &name); // name: for the message
    void end_stream(const std::string &id, const std::string &name);    // the game and the others go on
    void set_web_login(const std::string &user, const std::string &password); // turns the web page on
    void web_login_on();                                                       // with the stored login
    void web_login_off();                                                      // keeps the login (an older host removes it)
    void web_login_forget();                                                   // removes the login
    // verb: MOVE, USE or CANCEL; to: a drive folder or "internal" (empty for CANCEL). The host does it at its next start, so
    // after "OK pending" the host is restarted, as by restart_host.
    void change_data_location(const std::string &verb, const std::string &to);
    void clear_haptic_block(); // the host tries the haptic channel again (issue 91)
    void start_host();
    void stop_host();
    void restart_host();
    void save_config(const Values &values, bool restart);
    void set_autoload(bool on);
    void refresh();
    void make_report();         // writes kReportPath; the outcome comes as a message
    void serve_report(bool on); // while on and the host runs, the report is at http://<console>:kReportPort/
    void set_app_version(const std::string &version);
    std::string report();

  private:
    enum class Kind
    {
        pin,
        deny,
        rename_device,
        remove_device,
        end_stream,
        web_set,
        web_on,
        web_off,
        web_forget,
        start,
        stop,
        restart,
        data_change,
        haptics_clear,
        save,
        autoload_on,
        autoload_off,
        refresh,
        report,
    };
    struct Job
    {
        Kind kind;
        std::string a, b, c;
        Values values;
        bool flag = false;
    };

    static void *thread_main(void *self);
    void run();
    void push(Job job);
    void set_busy(const std::string &text);
    void finish(const std::string &message, bool ok);

    void prepare_files();
    void prepare_through_host();
    bool same_as_bundled();
    bool bridged_ = false; // no /data here: a host answered, so its files were read. Worker thread only.
    bool host_seen_ = false; // the last poll found a host. Worker thread only.
    void read_files();
    // Follows the pointer file to where sunshine.conf and sunshine_state.json are (issue 89): conf_path_ and state_path_.
    void resolve_data_location();
    std::string conf_path_ = kConfPath;   // worker thread only
    std::string state_path_ = kStatePath; // worker thread only
    std::string build_report();
    void poll();
    bool wait_control(bool open, int timeout_ms);
    std::string launch();
    // QUIT, then the wait until the host has let go: longer when it may have UPnP on (host_upnp_), since it removes its
    // router mappings last.
    std::string quit_and_wait();
    // sunshine.conf had UPnP on at a read since the running host started (for a host that ran before the app: since the app
    // started), or before a save: that host removes its router mappings when it stops. Worker thread only.
    bool host_upnp_ = false;
    std::string sync_slot();

    void do_pin(const Job &job);
    void do_deny(const Job &job);
    void do_rename_device(const Job &job);
    void do_remove_device(const Job &job);
    void do_end_stream(const Job &job);
    void do_web(const Job &job);
    void do_start();
    void do_stop();
    void do_restart();
    void do_data_change(const Job &job);
    void do_haptics_clear();
    void do_save(const Job &job);
    void do_autoload(bool on);
    std::string autoload_direct(bool on);
    void do_report();

    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Job> jobs_;
    Snapshot state_;
    bool stop_ = false;
    bool started_ = false;
    std::atomic<bool> serve_{false};
    std::string report_;
    std::string app_version_;
    std::uint32_t own_firmware_ = 0; // what the title itself could read
};

} // namespace psapp
