// GeckGo Zero-Telemetry & Hardened Gecko Core AutoConfig (lockPref)
// Locked at libxul initialization. Zero telemetry, zero Glean/FOG, zero crash pings, zero WAN callbacks.

// 1. Complete Removal / Lockout of Mozilla Telemetry, Glean, FOG & Crash Reporting
lockPref("toolkit.telemetry.enabled", false);
lockPref("toolkit.telemetry.unified", false);
lockPref("toolkit.telemetry.archive.enabled", false);
lockPref("toolkit.telemetry.server", "data:,");
lockPref("toolkit.telemetry.bhrPing.enabled", false);
lockPref("toolkit.telemetry.firstShutdownPing.enabled", false);
lockPref("toolkit.telemetry.newProfilePing.enabled", false);
lockPref("toolkit.telemetry.shutdownPingSender.enabled", false);
lockPref("toolkit.telemetry.updatePing.enabled", false);
lockPref("toolkit.telemetry.pioneer-new-studies-available", false);
lockPref("toolkit.telemetry.coverage.opt-out", true);
lockPref("toolkit.coverage.opt-out", true);
lockPref("toolkit.coverage.endpoint.base", "");
lockPref("telemetry.fog.artifact_build", false);
lockPref("datareporting.healthreport.uploadEnabled", false);
lockPref("datareporting.policy.dataSubmissionEnabled", false);
lockPref("datareporting.usage.uploadEnabled", false);
lockPref("breakpad.reportURL", "");
lockPref("browser.tabs.crashReporting.sendReport", false);
lockPref("browser.crashReports.unsubmittedCheck.autoSubmit2", false);
lockPref("browser.ping-centre.telemetry", false);
lockPref("app.normandy.enabled", false);
lockPref("app.normandy.api_url", "");
lockPref("app.shield.optoutstudies.enabled", false);
lockPref("messaging-system.rsexperimentloader.enabled", false);
lockPref("services.settings.server", "");
lockPref("dom.private-attribution.submission.enabled", false);
lockPref("beacon.enabled", false);
lockPref("browser.send_pings", false);
lockPref("dom.push.enabled", false);
lockPref("dom.push.connection.enabled", false);

// 1b. Zero Local Diagnostic, History, Session Crash-Store & Network Logging
lockPref("places.history.enabled", false);
lockPref("browser.sessionstore.resume_from_crash", false);
lockPref("browser.sessionstore.max_tabs_undo", 0);
lockPref("devtools.console.stdout.content", false);
lockPref("browser.dom.window.dump.enabled", false);
lockPref("network.http.logging.enabled", false);

// 2. Disable DNS-over-HTTPS (TRR), OCSP WAN Pings, Captive Portals & Speculative Connections
lockPref("network.trr.mode", 5);
lockPref("network.dns.disablePrefetch", true);
lockPref("network.dns.disablePrefetchFromHTTPS", true);
lockPref("network.predictor.enabled", false);
lockPref("network.prefetch-next", false);
lockPref("network.http.speculative-parallel-limit", 0);
lockPref("network.captive-portal-service.enabled", false);
lockPref("network.connectivity-service.enabled", false);
lockPref("security.OCSP.enabled", 0);
lockPref("geo.provider.network.url", "");
lockPref("browser.safebrowsing.malware.enabled", false);
lockPref("browser.safebrowsing.phishing.enabled", false);
lockPref("browser.safebrowsing.downloads.remote.enabled", false);
lockPref("extensions.getAddons.cache.enabled", false);
lockPref("extensions.blocklist.enabled", false);

// 3. SpiderMonkey & Attack-Surface Hardening
lockPref("javascript.options.ion", true);
lockPref("javascript.options.baselinejit", true);
lockPref("javascript.options.wasm", true);
lockPref("javascript.options.wasm_baselinejit", true);
lockPref("security.mixed_content.block_active_content", true);
lockPref("security.mixed_content.block_display_content", true);
lockPref("network.http.referer.XOriginPolicy", 2);
lockPref("dom.security.https_first", true);

// 4. Hardware Sensors, Clipboard & WebRTC Isolation
lockPref("geo.enabled", false);
lockPref("media.navigator.enabled", false);
lockPref("device.sensors.enabled", false);
lockPref("dom.battery.enabled", false);
lockPref("media.peerconnection.ice.default_address_only", true);
lockPref("media.peerconnection.ice.proxy_only_if_behind_proxy", true);

// 5. Native Wayland + WebRender GPU acceleration on Fedora 44–45 (Kernel 7.3.1+)
lockPref("gfx.webrender.all", true);
lockPref("gfx.wayland.dmabuf-webgl.enabled", true);
lockPref("gfx.wayland.dmabuf-vaapi.enabled", true);
lockPref("widget.wayland.fractional-scale.enabled", true);
lockPref("widget.wayland.opaque-region.enabled", true);
lockPref("media.ffmpeg.vaapi.enabled", true);
