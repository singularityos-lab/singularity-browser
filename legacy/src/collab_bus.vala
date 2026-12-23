namespace Singularity.Apps.Browser {

    [DBus (name = "dev.sinty.Collab.Page1")]
    public class PageCollabBus : Object {
        private unowned BrowserApp app;

        public PageCollabBus (BrowserApp app) {
            this.app = app;
        }

        public void receive (string title, string payload, string from) throws Error {
            var o = Singularity.Collab.Shared.decode (payload);
            string url = o != null ? o.get_string_member_with_default ("url", "") : "";
            if (!BrowseTogether.is_web (url)) throw new IOError.INVALID_DATA ("not a web page");
            app.open_shared_page (url);
        }

        public void join (string session, string title, string snapshot, string role, string from) throws Error {
            var probe = new Singularity.Collab.Document ();
            var whole = Singularity.Collab.Shared.decode (snapshot);
            if (whole != null) probe.load (whole.get_string_member_with_default ("page", ""));
            if (!BrowseTogether.is_web (probe.get ("url"))) throw new IOError.INVALID_DATA ("not a web page");
            var tab = app.open_shared_page ("about:blank");
            var win = tab.get_root () as BrowserWindow;
            var together = BrowseTogether.join (tab, session, title, snapshot, from);
            if (win != null) win.attach_together (tab, together);
            else tab.together = together;
        }
    }
}
