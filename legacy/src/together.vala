namespace Singularity.Apps.Browser {

    public class BrowseTogether : Object {
        public const string WORLD = "singularity-together";
        public const string HANDLER = "singularityTogether";

        private unowned BrowserTab tab;
        private Singularity.Collab.Record record;
        private Singularity.Collab.Document page;
        private Singularity.Collab.Document notes;
        private Singularity.Collab.Document form;
        public Singularity.Collab.Session session { get; private set; }
        public string following { get; private set; default = ""; }
        private Gee.HashMap<string, double?> positions = new Gee.HashMap<string, double?> ();
        private Gee.HashMap<string, string> places = new Gee.HashMap<string, string> ();
        private bool page_ready = false;

        public signal void people_changed ();
        public signal void ended ();
        public signal void message (string text);

        private BrowseTogether (BrowserTab tab, Singularity.Collab.Record record, string title) {
            this.tab = tab;
            this.record = record;
            page = record.document ("page");
            notes = record.document ("notes");
            form = record.document ("form");
            session = new Singularity.Collab.Session ("Page", title, record);
            page.changed.connect ((key, value, author) => {
                if (key == "url" && value != null && is_web (value) && value != tab.uri) tab.load (value);
            });
            notes.changed.connect (() => push_notes ());
            form.changed.connect ((key, value, author) => {
                string field;
                if (field_of (key, out field)) run ("window.__sintyTogether.field(%s, %s)".printf (js_string (field), js_string (value ?? "")));
            });
            record.presence.connect ((author, state) => {
                positions[author] = state.has_member ("y") ? state.get_double_member ("y") : 0.0;
                places[author] = state.get_string_member_with_default ("url", "");
                push_people ();
                if (author == following && places[author] == tab.uri) {
                    run ("window.__sintyTogether.scroll(%s)".printf (number (positions[author])));
                }
            });
            session.person_joined.connect ((name) => {
                message (_("%s is browsing with you").printf (name));
                send_position (0);
                push_people ();
                people_changed ();
            });
            session.person_left.connect ((name) => {
                positions.unset (name);
                places.unset (name);
                if (following == name) following = "";
                message (_("%s stopped browsing with you").printf (name));
                push_people ();
                people_changed ();
            });
            session.closed.connect (() => {
                run ("window.__sintyTogether.stop()");
                ended ();
            });
        }

        private static Singularity.Collab.Record new_record () {
            var r = new Singularity.Collab.Record ();
            r.add ("page", new Singularity.Collab.Document ());
            r.add ("notes", new Singularity.Collab.Document ());
            r.add ("form", new Singularity.Collab.Document ());
            return r;
        }

        public static BrowseTogether host (BrowserTab tab) {
            var r = new_record ();
            var start = new Gee.HashMap<string, string> ();
            start["url"] = tab.uri;
            start["title"] = tab.display_title;
            r.document ("page").load_values (start);
            var t = new BrowseTogether (tab, r, tab.display_title);
            t.start_page ();
            return t;
        }

        public static BrowseTogether join (BrowserTab tab, string session_id, string title, string snapshot, string from) {
            var r = new_record ();
            r.load (snapshot);
            var t = new BrowseTogether (tab, r, title);
            t.session.join (session_id, from);
            string url = r.document ("page").get ("url") ?? "";
            if (is_web (url) && url != tab.uri) tab.load (url);
            else t.start_page ();
            return t;
        }

        public static bool is_web (string? url) {
            if (url == null) return false;
            string? scheme = Uri.peek_scheme (url);
            return scheme == "https" || scheme == "http";
        }

        public static string payload_for (BrowserTab tab) {
            var o = new Json.Object ();
            o.set_string_member ("url", tab.uri);
            o.set_string_member ("title", tab.display_title);
            return Singularity.Collab.Shared.encode (o);
        }

        public Gee.List<string> people () {
            return session.people;
        }

        public void invite (Sit.Widget anchor) {
            session.pick_and_share (anchor, (person) => message (_("Invitation sent to %s").printf (person.name)));
        }

        public void stop () {
            run ("window.__sintyTogether.stop()");
            session.stop.begin ();
        }

        public void follow (string name) {
            following = following == name ? "" : name;
            if (following == "" || !positions.has_key (following)) return;
            string url = places[following] ?? "";
            if (is_web (url) && url != tab.uri) {
                tab.load (url);
                return;
            }
            run ("window.__sintyTogether.scroll(%s)".printf (number (positions[following])));
        }

        public void navigated (string url) {
            page_ready = false;
            if (!is_web (url) || url == page.get ("url")) return;
            page.set ("url", url);
            page.set ("title", tab.display_title);
        }

        public async void add_note (string comment) {
            string quote = "";
            try {
                var v = yield tab.view.evaluate_javascript ("window.__sintyTogether.selection()", -1, WORLD, null, null);
                quote = v.to_string ().strip ();
            } catch (Error e) {
                warning ("together: %s", e.message);
            }
            if (quote == "") {
                message (_("Select some text on the page first"));
                return;
            }
            var o = new Json.Object ();
            o.set_string_member ("url", tab.uri);
            o.set_string_member ("quote", quote);
            o.set_string_member ("comment", comment);
            o.set_string_member ("author", Environment.get_real_name () != "Unknown" ? Environment.get_real_name () : Environment.get_user_name ());
            notes.set (Uuid.string_random (), Singularity.Collab.Shared.encode (o));
            push_notes ();
        }

        public Gee.Map<string, string> page_notes () {
            var map = new Gee.TreeMap<string, string> ();
            foreach (var e in notes.values ().entries) {
                var n = Singularity.Collab.Shared.decode (e.value);
                if (n == null || n.get_string_member_with_default ("url", "") != tab.uri) continue;
                map[e.key] = n.get_string_member_with_default ("quote", "");
            }
            return map;
        }

        public void remove_note (string id) {
            notes.set (id, null);
            push_notes ();
        }

        public void on_message (string data) {
            var o = Singularity.Collab.Shared.decode (data);
            if (o == null) return;
            switch (o.get_string_member_with_default ("t", "")) {
                case "ready":
                    start_page ();
                    break;
                case "field":
                    form.set (field_key (o.get_string_member_with_default ("k", "")), o.get_string_member_with_default ("v", ""));
                    break;
                case "scroll":
                    send_position (o.has_member ("y") ? o.get_double_member ("y") : 0);
                    break;
                case "unnote":
                    remove_note (o.get_string_member_with_default ("id", ""));
                    break;
                default:
                    break;
            }
        }

        private void start_page () {
            page_ready = true;
            run ("window.__sintyTogether.start()");
            var values = new Json.Object ();
            string prefix = tab.uri + "\n";
            foreach (var e in form.values ().entries) {
                if (e.key.has_prefix (prefix)) values.set_string_member (e.key.substring (prefix.length), e.value);
            }
            run ("window.__sintyTogether.fields(%s)".printf (json (values)));
            push_notes ();
            push_people ();
        }

        private void send_position (double y) {
            var state = new Json.Object ();
            state.set_double_member ("y", y);
            state.set_string_member ("url", tab.uri);
            record.set_presence (state);
        }

        private string field_key (string field) {
            return tab.uri + "\n" + field;
        }

        private bool field_of (string key, out string field) {
            string prefix = tab.uri + "\n";
            field = key.has_prefix (prefix) ? key.substring (prefix.length) : "";
            return field != "";
        }

        private void push_notes () {
            if (!page_ready) return;
            var list = new Json.Array ();
            foreach (var e in notes.values ().entries) {
                var n = Singularity.Collab.Shared.decode (e.value);
                if (n == null || n.get_string_member_with_default ("url", "") != tab.uri) continue;
                n.set_string_member ("id", e.key);
                list.add_object_element (n);
            }
            var node = new Json.Node (Json.NodeType.ARRAY);
            node.set_array (list);
            run ("window.__sintyTogether.notes(%s)".printf (Json.to_string (node, false)));
        }

        private void push_people () {
            if (!page_ready) return;
            var list = new Json.Array ();
            foreach (var e in positions.entries) {
                if ((places[e.key] ?? "") != tab.uri) continue;
                var p = new Json.Object ();
                p.set_string_member ("name", e.key);
                p.set_string_member ("color", Singularity.PresenceColors.for_id (e.key));
                p.set_double_member ("y", e.value ?? 0.0);
                list.add_object_element (p);
            }
            var node = new Json.Node (Json.NodeType.ARRAY);
            node.set_array (list);
            run ("window.__sintyTogether.people(%s)".printf (Json.to_string (node, false)));
        }

        private void run (string code) {
            if (tab.view == null) return;
            tab.view.evaluate_javascript.begin ("window.__sintyTogether && " + code, -1, WORLD, null, null, (obj, res) => {
                try {
                    tab.view.evaluate_javascript.end (res);
                } catch (Error e) {
                    debug ("together: %s", e.message);
                }
            });
        }

        private static string json (Json.Object o) {
            var node = new Json.Node (Json.NodeType.OBJECT);
            node.set_object (o);
            return Json.to_string (node, false);
        }

        private static string number (double? v) {
            var buf = new char[double.DTOSTR_BUF_SIZE];
            return (v ?? 0.0).to_str (buf);
        }

        private static string js_string (string s) {
            var node = new Json.Node (Json.NodeType.VALUE);
            node.set_string (s);
            return Json.to_string (node, false).replace ("<", "\\u003c").replace (" ", "\\u2028").replace (" ", "\\u2029");
        }

        public static string script () {
            return """(function () {
  if (window.__sintyTogether) return;
  var post = function (m) { window.webkit.messageHandlers.singularityTogether.postMessage (JSON.stringify (m)); };
  var active = false, applying = false, notes = [], people = [], bar = null, timer = 0;
  var SKIP = ['password', 'hidden', 'file', 'submit', 'button', 'reset', 'image'];
  function fields () { return Array.prototype.slice.call (document.querySelectorAll ('input,textarea,select')); }
  function keyOf (el) {
    if (!el || !el.tagName) return null;
    var tag = el.tagName.toLowerCase ();
    if (tag !== 'input' && tag !== 'textarea' && tag !== 'select') return null;
    var type = (el.type || '').toLowerCase ();
    if (SKIP.indexOf (type) >= 0) return null;
    var ac = (el.getAttribute ('autocomplete') || '').toLowerCase ();
    if (ac.indexOf ('cc-') >= 0 || ac.indexOf ('password') >= 0 || ac === 'one-time-code') return null;
    var form = el.form ? Array.prototype.indexOf.call (document.forms, el.form) : -1;
    var name = el.name || el.id || ('#' + fields ().indexOf (el));
    if (type === 'radio') name += '=' + el.value;
    return form + '|' + tag + '|' + name;
  }
  function valueOf (el) {
    var type = (el.type || '').toLowerCase ();
    if (type === 'checkbox' || type === 'radio') return el.checked ? '1' : '0';
    return el.value;
  }
  function setValue (el, v) {
    var type = (el.type || '').toLowerCase ();
    if (type === 'checkbox' || type === 'radio') {
      el.checked = v === '1';
    } else {
      var proto = Object.getPrototypeOf (el);
      var desc = Object.getOwnPropertyDescriptor (proto, 'value');
      if (desc && desc.set) desc.set.call (el, v); else el.value = v;
    }
    el.dispatchEvent (new Event ('input', { bubbles: true }));
    el.dispatchEvent (new Event ('change', { bubbles: true }));
  }
  function onEdit (e) {
    if (!active || applying) return;
    var k = keyOf (e.target);
    if (k) post ({ t: 'field', k: k, v: valueOf (e.target) });
  }
  document.addEventListener ('input', onEdit, true);
  document.addEventListener ('change', onEdit, true);
  function ratio () {
    var max = Math.max (1, document.documentElement.scrollHeight - window.innerHeight);
    return Math.min (1, Math.max (0, window.scrollY / max));
  }
  window.addEventListener ('scroll', function () {
    if (!active || applying) return;
    clearTimeout (timer);
    timer = setTimeout (function () { post ({ t: 'scroll', y: ratio () }); }, 120);
  }, { passive: true });
  function clearMarks () {
    document.querySelectorAll ('mark[data-sinty-note]').forEach (function (m) {
      var parent = m.parentNode;
      while (m.firstChild) parent.insertBefore (m.firstChild, m);
      parent.removeChild (m);
      parent.normalize ();
    });
  }
  function textNodes () {
    var list = [], walker = document.createTreeWalker (document.body, NodeFilter.SHOW_TEXT, {
      acceptNode: function (n) {
        var p = n.parentNode;
        if (!p || p.closest ('script,style,noscript,textarea,[data-sinty-bar]')) return NodeFilter.FILTER_REJECT;
        return NodeFilter.FILTER_ACCEPT;
      }
    });
    var n;
    while ((n = walker.nextNode ())) list.push (n);
    return list;
  }
  function mark (note) {
    var nodes = textNodes (), whole = '', starts = [];
    nodes.forEach (function (n) { starts.push (whole.length); whole += n.data; });
    var at = whole.indexOf (note.quote);
    if (at < 0) return;
    var end = at + note.quote.length;
    var title = note.author + (note.comment ? ': ' + note.comment : '');
    for (var i = nodes.length - 1; i >= 0; i--) {
      var s = starts[i], e = s + nodes[i].data.length;
      if (e <= at || s >= end) continue;
      var node = nodes[i];
      var from = Math.max (0, at - s), to = Math.min (node.data.length, end - s);
      if (to < node.data.length) node.splitText (to);
      if (from > 0) node = node.splitText (from);
      var m = document.createElement ('mark');
      m.setAttribute ('data-sinty-note', note.id);
      m.title = title;
      m.style.cssText = 'background:rgba(255,213,79,.55);color:inherit;border-radius:2px;cursor:help;';
      node.parentNode.insertBefore (m, node);
      m.appendChild (node);
    }
  }
  function render () {
    clearMarks ();
    if (!active) return;
    notes.forEach (mark);
  }
  function drawPeople () {
    if (bar) bar.remove ();
    bar = null;
    if (!active || people.length === 0) return;
    bar = document.createElement ('div');
    bar.setAttribute ('data-sinty-bar', '');
    bar.style.cssText = 'position:fixed;top:0;right:0;bottom:0;width:0;z-index:2147483647;pointer-events:none;';
    people.forEach (function (p) {
      var chip = document.createElement ('div');
      chip.textContent = p.name;
      chip.title = p.name;
      chip.style.cssText = 'position:absolute;right:6px;transform:translateY(-50%);pointer-events:auto;cursor:pointer;white-space:nowrap;font:600 12px system-ui,sans-serif;color:#fff;padding:3px 8px;border-radius:999px;box-shadow:0 1px 3px rgba(0,0,0,.3);background:' + p.color + ';top:' + (8 + p.y * (window.innerHeight - 16)) + 'px;';
      chip.addEventListener ('click', function () { api.scroll (p.y); });
      bar.appendChild (chip);
    });
    document.documentElement.appendChild (bar);
  }
  var api = {
    start: function () { active = true; render (); drawPeople (); },
    stop: function () { active = false; notes = []; people = []; render (); drawPeople (); },
    field: function (k, v) {
      applying = true;
      fields ().forEach (function (el) { if (keyOf (el) === k && valueOf (el) !== v) setValue (el, v); });
      applying = false;
    },
    fields: function (map) { for (var k in map) api.field (k, map[k]); },
    scroll: function (y) {
      applying = true;
      var max = Math.max (0, document.documentElement.scrollHeight - window.innerHeight);
      window.scrollTo ({ top: y * max, behavior: 'smooth' });
      setTimeout (function () { applying = false; }, 600);
    },
    notes: function (list) { notes = list; render (); },
    people: function (list) { people = list; drawPeople (); },
    selection: function () { return window.getSelection ().toString (); }
  };
  window.__sintyTogether = api;
  window.addEventListener ('resize', drawPeople);
  post ({ t: 'ready' });
}) ();""";
        }
    }
}
