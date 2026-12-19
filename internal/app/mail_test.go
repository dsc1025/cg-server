package app

import (
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"io"
	"strings"
	"testing"
	"time"
)

func TestMailRoutes(t *testing.T) {
	s, clients := visibilityServer(t)
	s.cfg.messages = map[int32]string{1285: "sent %s", 1287: "group", 1296: "%s rejected %s", 1289: "cannot %s", 1318: "offline", 1322: "profile %s", 1448: "guild %s", 1449: "guild group"}
	r := gameplayRouter(s)
	at := time.Date(2026, 1, 2, 3, 4, 5, 0, time.Local)
	p, q, b := s.links[0], s.links[1], s.links[2]
	v, w, u := s.observer(p), s.observer(q), s.observer(b)
	send := func(line string) string {
		t.Helper()
		status, out := r.route(p.entry, p.owner, []byte(line), at)
		if status != handled {
			t.Fatal(status, line)
		}
		return string(out)
	}
	read := func(slot int, want string) {
		t.Helper()
		s.sendSelection(s.links[slot], []byte("end\n"))
		want += "end\n"
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[slot], buf); err != nil || string(buf) != want {
			t.Fatalf("slot %d got %q want %q %v", slot, buf, want, err)
		}
	}
	body := "你 好|a,b\\c\n"
	mail := func(op string, idx int32) string {
		return send(Numbers(op+" "+protocol.Number(idx)+" "+protocol.Escape(body), 7))
	}
	payload := protocol.Escape("2026/ 1/ 2  3:04|" + body + "|-1")
	packet := "Mhbt 5 " + payload + " 7 \n"
	v.bundle.SetContact(v.lock.Key, 0, makeContact(w, 1))
	v.bundle.SetContact(v.lock.Key, 1, makeContact(u, 2))
	if mail("CV", 0) != textPacket("Zd", "b rejected b") || v.login.State.SendMailCount != 0 {
		t.Fatal("refused")
	}
	w.bundle.SetContact(w.lock.Key, 5, makeContact(v, 1))
	for range 2 {
		if mail("CV", 0) != textPacket("Zd", "sent b") {
			t.Fatal("direct")
		}
	}
	read(1, packet+packet)
	if mail("CV", 1024) != textPacket("Zd", "group") || v.login.State.SendMailCount != 3 {
		t.Fatal("group")
	}
	read(1, packet)
	read(2, "")
	u.bundle.SetContact(u.lock.Key, 3, makeContact(v, 1))
	w.bundle.SetContact(w.lock.Key, 5, storage.Contact{})
	if mail("CV", 1025) != "" {
		t.Fatal("stop group")
	}
	read(2, "")
	w.bundle.SetContact(w.lock.Key, 5, makeContact(v, 1))
	q.entry.Closing = true
	if mail("CV", 0) != textPacket("Zd", "sent b") || s.mailCount != 1 {
		t.Fatal("queue")
	}
	if mail("CV", 1025) != textPacket("Zd", "group") || s.mailCount != 1 {
		t.Fatal("online only")
	}
	read(2, "Mhbt 3 "+payload+" 7 \n")
	q.entry.Closing = false
	s.flushMail(q)
	s.flushMail(q)
	read(1, packet)
	if s.mailCount != 0 {
		t.Fatal("replay")
	}
	q.entry.Closing = true
	mail("CV", 0)
	w.bundle.SetContact(w.lock.Key, 5, storage.Contact{})
	q.entry.Closing = false
	s.flushMail(q)
	read(0, textPacket("Zd", "b rejected b"))
	read(1, "")
	if s.mailCount != 0 {
		t.Fatal("bounce")
	}
	v.login.State.GuildID, v.login.State.Sequence = 12, 6
	v.login.State.TitleID = 0
	s.guilds = storage.GuildRegistry{12: {ID: 12, Members: []storage.GuildMember{{Key: v.lock.Key, Sequence: 6}, {Key: w.lock.Key, Sequence: 9, Title: 2, Name: "b"}}}}
	w.login.State.GuildID, w.login.State.Sequence, w.login.State.TitleID = 12, 9, 2
	u.login.State.GuildID, u.login.State.Sequence, u.login.State.TitleID = 13, 9, 2
	if mail("uId", 9) != textPacket("Zd", "guild b") || mail("uId", 1026) != textPacket("Zd", "guild group") {
		t.Fatal("guild")
	}
	read(1, strings.Repeat("Rll 6 "+payload+" 7 \n", 2))
	read(2, "")
	s.cfg.messages[1445] = "stale %s"
	g := s.guilds[12]
	for _, scenario := range []string{"deliver", "title", "leave", "rejoin", "sender"} {
		s.links[1] = nil
		if mail("uId", 1026) != textPacket("Zd", "guild group") || len(s.mailbox[w.lock.Key]) != 1 {
			t.Fatal(scenario)
		}
		s.links[1] = q
		before := append([]storage.GuildMember(nil), g.Members...)
		switch scenario {
		case "title":
			g.Members[1].Title = 3
			w.login.State.TitleID = 3
		case "leave":
			g.Members = g.Members[:1]
		case "rejoin":
			g.Members[1].Sequence++
			w.login.State.Sequence++
		case "sender":
			g.Members = g.Members[1:]
		}
		s.flushMail(q)
		if len(s.mailbox[w.lock.Key]) != 0 {
			t.Fatal(scenario)
		}
		if scenario == "deliver" {
			read(1, "Rll 6 "+payload+" 7 \n")
		} else {
			read(1, "")
			read(0, textPacket("Zd", "stale b"))
		}
		g.Members = before
		w.login.State.TitleID, w.login.State.Sequence = 2, 9
	}
	s.world.RegisterProfile(v.presence)
	s.world.RegisterProfile(w.presence)
	gh := func(name string) string {
		return send(Numbers("GH "+protocol.Escape(prepared("1|"+name+"|你好,\\\n", 2047)), 3))
	}
	if gh("wrong") != textPacket("Zd", "offline") || gh("b") != textPacket("Zd", "cannot b") {
		t.Fatal("profile filter")
	}
	v.profile.contacts[0] = w.lock.Key
	if gh("b") != textPacket("Zd", "cannot b") {
		t.Fatal("one sided")
	}
	w.profile.contacts[0] = v.lock.Key
	if gh("b") != textPacket("Zd", "profile b") {
		t.Fatal("profile")
	}
	read(1, "ow 0 "+protocol.Escape("2026/ 1/ 2  3:04|你好,\\\n|")+" 3 \n")
	send("wD 1 b \n")
	read(1, textPacket("cNB", "0|a"))
	if gh("b") != textPacket("Zd", "cannot b") {
		t.Fatal("deleted")
	}
	read(1, "")
}

func TestMailInbound(t *testing.T) {
	s, clients := visibilityServer(t)
	id := session.ID{Slot: 12, Serial: 10}
	s.upstream = &upstream{id: id, deliver: s.receiveMailMessage}
	v, w := s.observer(s.links[0]), s.observer(s.links[1])
	w.bundle.SetContact(w.lock.Key, 4, makeContact(v, 1))
	status, out := s.upstream.receive(id, []byte("Message a 1 b 1 hi 2 0 a\n"))
	if status != handled || string(out) != "MessageAck b 1 successful a \n" {
		t.Fatal(status, string(out))
	}
	want := "Mhbt 4 hi 2 \n"
	buf := make([]byte, len(want))
	if _, err := io.ReadFull(clients[1], buf); err != nil || string(buf) != want {
		t.Fatal(string(buf), err)
	}
	if _, out = s.upstream.receive(id, []byte("Message a 1 b 2 hi 2 0 a\n")); len(out) != 0 {
		t.Fatal("wrong registration")
	}
	if systemMail("a\\n\\nb") != "Zd a \nZd b \n" {
		t.Fatal("system")
	}
	for range 60 {
		if !s.queueMail(w.lock.Key, pendingMail{sender: v.lock.Key, payload: "hi"}) {
			t.Fatal("early rejection")
		}
	}
	if s.queueMail(w.lock.Key, pendingMail{}) || s.mailCount != 60 {
		t.Fatal("overflow")
	}
}
