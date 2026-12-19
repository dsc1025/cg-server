package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
	"time"
)

func TestShowWindowIdentity(t *testing.T) {
	for _, handler := range []string{"UseShowWindow", "USWn"} {
		s, v, use := cardFixture(t, handler)
		item := v.login.Items[8]
		item.Text[3], item.Fields[1] = "previous", 12345
		want := *item
		want.Text[3] = v.login.State.CDKey
		want.Fields[70], want.Fields[71], want.Fields[72] = v.login.State.Registration, 7, 12345
		for _, now := range []int32{100, 101} {
			if result, out := use(now); result != handled || out != "" || v.login.Items[8] != item ||
				*item != want || v.profileCard != nil || s.links[0].entry.HasWindow(-1, 20) {
				t.Fatal(handler, result, out, item)
			}
		}
	}
}

func TestProfileCardStaleConfirmation(t *testing.T) {
	s, v, use := cardFixture(t, "IuPC")
	p := s.links[0]
	s.cfg.messages[1351] = "%d %s"
	card := v.login.Items[8]
	card.Text[3] = "1"
	if result, out := use(100); result != failed || out != "" || p.entry.HasWindow(-1, 20) {
		t.Fatal("missing enemy definitions")
	}
	s.cfg.data.Enemies = &resource.Enemies{Bases: []resource.EnemyBase{{Name: "bird", Fields: [45]int32{32: 1}}}}
	open := func() {
		t.Helper()
		if result, out := use(100); result != handled || !strings.HasPrefix(out, "BZ ") || !p.entry.HasWindow(-1, 20) {
			t.Fatal("open", result, out)
		}
	}
	r := router{handlers: map[string]handler{"profile_window": s.receiveProfileWindow}}
	confirm := func(want *character.Item) {
		t.Helper()
		result, reply := r.route(p.entry, p.owner, []byte(Numbers("xD", 40, 30, 20, -1, 1)), time.Unix(101, 0))
		if result != handled || len(reply) != 0 || v.login.State.Album[0] != 0 || v.login.Items[8] != want {
			t.Fatal("stale confirmation", result, string(reply))
		}
	}
	open()
	replacement := *card
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.Items[8] = &replacement
		return true
	}) {
		t.Fatal("replace")
	}
	confirm(&replacement)
	open()
	v.login.State.ItemLimit = 8
	confirm(&replacement)
	v.login.State.ItemLimit = 28
	open()
	if !s.warpParty(p, resource.Point{Location: resource.Location{Floor: 2}, X: 45, Y: 34}, time.Unix(101, 0)) {
		t.Fatal("warp")
	}
	confirm(&replacement)
}

func TestProfileCardWindow(t *testing.T) {
	for _, handlerName := range []string{"ITEM_useProfileCard", "IuPC"} {
		s, v, use := cardFixture(t, handlerName)
		s.cfg.messages[1351], s.cfg.messages[1352] = "%d %s", "known"
		s.cfg.data.Enemies = &resource.Enemies{Bases: []resource.EnemyBase{{
			Name: "bird", Fields: [45]int32{3: 8, 4: 1, 5: 6, 6: 51, 7: 16, 8: 21, 14: 30, 17: 70, 24: 2, 28: 11, 29: 77, 32: 32, 33: 100, 34: 4},
		}}}
		s.cfg.data.Messages = resource.Messages{100: "a bird"}
		p := s.links[0]
		r := router{handlers: map[string]handler{"profile_window": s.receiveProfileWindow, "profile_query": s.receiveProfileQuery}}
		send := func(line string) string {
			t.Helper()
			result, reply := r.route(p.entry, p.owner, []byte(line), time.Unix(101, 0))
			if result != handled {
				t.Fatal(line, result)
			}
			return string(reply)
		}
		confirm := Numbers("xD", 40, 30, 20, -1, 1)
		cancel := Numbers("xD", 40, 30, 20, -1, 2)
		card := v.login.Items[8]
		card.Text[3] = "960"
		if result, out := use(100); result != handled || out != "" || p.entry.HasWindow(-1, 20) || send(Numbers("LaR", 32)) != "" {
			t.Fatal(handlerName, "unknown profile", out)
		}
		card.Text[3] = "32"
		open := func() {
			t.Helper()
			if result, out := use(100); result != handled || !strings.HasPrefix(out, "BZ ") || !p.entry.HasWindow(-1, 20) {
				t.Fatal(handlerName, "open", result, out)
			}
		}
		open()
		if send(cancel) != "" || send(confirm) != "" || v.login.Items[8] != card || v.login.State.Album[0] != 0 {
			t.Fatal(handlerName, "cancel")
		}
		open()
		if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
			l.Items[9], l.Items[8] = l.Items[8], nil
			return true
		}) {
			t.Fatal("move card")
		}
		detail := strings.TrimSuffix(Numbers("dM", 32, 77, 4, 2, 8, 0, 1, 9, 3, 4, 3, 0, 0, 7, 11), "\n") + protocol.Escape("a bird") + " bird \n"
		if out := send(confirm); out != textPacket("rU", "9|||||||||||||")+detail+Numbers("IYo", 32) || v.login.Items[9] != nil || v.login.State.Album[0] != -2147483648 {
			t.Fatal(handlerName, "register", out)
		}
		if send(confirm) != "" || send(Numbers("kza", 32)) != detail || send(Numbers("LaR", 32)) != textPacket("Dn "+protocol.Number(32), "bird") {
			t.Fatal(handlerName, "repeat or query")
		}
	}
}
