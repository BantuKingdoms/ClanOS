// C1: ustawienia Firefoksa w sesji Przeglądarki — /etc/firefox-esr/c1-sesja.js w jej warstwie, obok c1.js. W strefie
// aplikacji ze Sklepu, której linki otwiera Firefox (ADR 0133), na ich miejscu leży c1-linki.js.
// Adresy lokalne też przez przekaźnik: C1 im odmawia (reguła D3), strona nie sięga do programów strefy.
pref("network.proxy.no_proxies_on", "", locked);
pref("network.proxy.allow_hijacking_localhost", true, locked);
// Zamknięcie ostatniej karty nie zamyka przeglądarki: koniec przeglądarki to koniec strefy.
pref("browser.tabs.closeWindowWithLastTab", false);
