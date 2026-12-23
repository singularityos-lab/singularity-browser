namespace Singularity.Apps.Browser {

    public delegate BrowserTab? ExtensionTabOpener (string uri, bool active);

    public class ExtensionHost : Object {
        private static unowned ExtensionHost? current = null;
        private static Sit.WebExtensionHost callbacks;

        private ExtensionManager manager;
        private Profile profile;
        private Gee.HashMap<string, string> engine_ids = new Gee.HashMap<string, string> ();

        public ExtensionTabOpener? opener;

        public signal void action_changed (string id);
        public signal void popup_requested (string id);

        public ExtensionHost (ExtensionManager manager, Profile profile) {
            this.manager = manager;
            this.profile = profile;
            current = this;
            callbacks = Sit.WebExtensionHost () {
                open_tab = open_tab,
                close_tab = close_tab,
                activate_tab = activate_tab,
                action_changed = engine_action_changed,
                open_popup = engine_open_popup,
                user_data = null
            };
            Sit.WebView.set_extension_host (callbacks);
            manager.changed.connect (sync);
            sync ();
        }

        public string? badge_for (string id) {
            var action = action_of (id);
            if (action == null || !action.has_member ("badge")) return null;
            return action.get_string_member ("badge");
        }

        public string? popup_url (string id) {
            var action = action_of (id);
            if (action == null || !action.has_member ("popup")) return null;
            string popup = action.get_string_member ("popup");
            return popup != "" ? popup : null;
        }

        public string? page_url (Extension extension, string path) {
            string? engine = engine_ids[extension.id];
            if (engine == null) return null;
            string relative = path;
            while (relative.has_prefix ("/")) relative = relative.substring (1);
            return "fotone-extension://" + engine + "/" + relative;
        }

        public void action_clicked (Extension extension) {
            string? engine = engine_ids[extension.id];
            if (engine != null) Sit.WebView.click_extension_action (engine);
        }

        public Sit.WebView create_page_view () {
            var view = (WebKit.WebView) Object.new (typeof (WebKit.WebView),
                "display", Sit.WebView.get_display (),
                "network-session", profile.session,
                "web-context", profile.context,
                "settings", profile.web_settings);
            return (Sit.WebView) new Sit.WebView.with_web_view (view);
        }

        private Json.Object? action_of (string id) {
            string? engine = engine_ids[id];
            if (engine == null) return null;
            string? text = Sit.WebView.get_extension_action (engine);
            if (text == null) return null;
            try {
                var node = Json.from_string (text);
                if (node != null && node.get_node_type () == Json.NodeType.OBJECT) return node.get_object ();
            } catch (Error e) {
                warning ("Extension action could not be read: %s", e.message);
            }
            return null;
        }

        private void sync () {
            var wanted = new Gee.HashSet<string> ();
            foreach (var extension in manager.extensions) {
                if (!manager.is_enabled (extension.id)) continue;
                wanted.add (extension.id);
                if (engine_ids.has_key (extension.id)) continue;
                try {
                    engine_ids[extension.id] = Sit.WebView.install_extension (extension.path);
                } catch (Error e) {
                    warning ("Extension %s could not be started: %s", extension.id, e.message);
                }
            }
            foreach (string id in engine_ids.keys.to_array ()) {
                if (wanted.contains (id)) continue;
                Sit.WebView.remove_extension (engine_ids[id]);
                engine_ids.unset (id);
            }
            action_changed ("");
        }

        private string? browser_id (string engine) {
            foreach (var entry in engine_ids.entries) {
                if (entry.value == engine) return entry.key;
            }
            return null;
        }

        private static unowned Sit.WebView? open_tab (string uri, bool active, void* data) {
            if (current == null || current.opener == null) return null;
            var tab = current.opener (uri, active);
            if (tab == null) return null;
            return tab.frame;
        }

        private static void close_tab (Sit.WebView view, void* data) {
            var tab = BrowserTab.of_frame (view);
            if (tab != null) tab.close_requested ();
        }

        private static void activate_tab (Sit.WebView view, void* data) {
            var tab = BrowserTab.of_frame (view);
            if (tab != null) tab.activate_requested ();
        }

        private static void engine_action_changed (string id, void* data) {
            if (current == null) return;
            string? owner = current.browser_id (id);
            if (owner != null) current.action_changed (owner);
        }

        private static void engine_open_popup (string id, void* data) {
            if (current == null) return;
            string? owner = current.browser_id (id);
            if (owner != null) current.popup_requested (owner);
        }
    }
}
