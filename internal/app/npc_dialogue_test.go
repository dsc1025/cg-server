package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"strconv"
	"strings"
	"testing"
	"time"
)

func shopFixture(t *testing.T) (*server, *player, *game.NPC, func(string) string) {
	return shopStockFixture(t, "100|-1")
}

func shopStockFixture(t *testing.T, products string) (*server, *player, *game.NPC, func(string) string) {
	t.Helper()
	s, v, send := gmFixture(t)
	v.login.State.Dir = 2
	d := s.cfg.data
	d.Messages = resource.Messages{1: "welcome", 2: "buy", 3: "cost", 4: "confirm", 5: "sell", 6: "again"}
	d.Items = &resource.Items{Templates: []resource.Template{{Fields: [79]int32{0: 100, 1: 101, 2: 50, 3: 30, 10: 4, 56: 1}, Text: [13]string{1: "药"}}}, Index: map[int32]int{100: 0}}
	d.NPCs = []resource.NPC{{Type: 15, Name: "商店", Fields: [22]int32{6: 1, 7: 42, 8: 30, 9: 42, 10: 30, 17: 6, 18: 14051, 20: 1},
		Argument: "120|50|3|1|2|3|4|5|6|" + strings.Repeat("1|", 48) + products}}
	s.itemRoll = func(lo, hi int) int { return lo }
	if s.world.SpawnNPCs(time.Unix(10, 0), false, game.NPCFactory{Roll: s.itemRoll}) != 1 {
		t.Fatal("shop spawn")
	}
	var shop *game.NPC
	for _, h := range s.world.Objects.At(game.Cell{Floor: 1, X: 42, Y: 30}) {
		if n := s.world.NPC(h); n != nil {
			shop = n
		}
	}
	if shop == nil {
		t.Fatal("shop object")
	}
	return s, v, shop, send
}

func shopReply(t *testing.T, s *server, p *link, seq, object, button int32, text string) string {
	t.Helper()
	return shopReplySerial(t, s, p, seq, object, button, text, p.entry.ShopSerial())
}

func shopReplySerial(t *testing.T, s *server, p *link, seq, object, button int32, text string, serial uint64) string {
	t.Helper()
	r := gameplayRouter(s)
	line := strings.TrimSuffix(Numbers("xD", p.recipient.X, p.recipient.Y, seq, object, button), "\n")
	if seq >= 333 && seq <= 335 {
		line += strconv.FormatUint(serial, 10) + " "
	}
	if text != "" {
		line += protocol.Escape(text) + " "
	}
	result, reply := r.route(p.entry, p.owner, []byte(line+"\n"), time.Unix(101, 0))
	if result != handled {
		t.Fatal(result, line)
	}
	return string(reply)
}

func TestShopSerial(t *testing.T) {
	s, v, n, send := shopFixture(t)
	p := s.links[0]
	obj := int32(n.Object.Number())
	v.login.State.Gold = 500
	v.login.State.ItemLimit = 28
	menu := send("hi")
	first := p.entry.ShopSerial()
	check := func(out string, parent uint64) {
		t.Helper()
		current := p.entry.ShopSerial()
		prefix := " " + strconv.FormatUint(current, 10) + "|" + strconv.FormatUint(parent, 10) + "|"
		if current <= parent || !strings.Contains(out, prefix) {
			t.Fatal(current, parent, out)
		}
	}
	check(menu, 0)
	if shopReply(t, s, p, 333, obj, 0, "") != "" || !p.entry.HasWindow(obj, 333) {
		t.Fatal("truncated request consumed menu")
	}
	check(shopReply(t, s, p, 333, obj, 0, "1"), first)
	order := p.entry.ShopSerial()
	result := shopReply(t, s, p, 335, obj, 0, "0|1")
	check(result, order)
	if !strings.Contains(result, "|refresh") || v.login.State.Gold != 440 {
		t.Fatal(result)
	}
	refresh := p.entry.ShopSerial()
	if shopReplySerial(t, s, p, 333, obj, 0, "1", first) != "" || !p.entry.HasWindow(obj, 333) {
		t.Fatal("old menu consumed refresh")
	}
	check(shopReply(t, s, p, 333, obj, 0, "1"), refresh)
	next := p.entry.ShopSerial()
	for _, serial := range []uint64{0, order, next + 1} {
		if shopReplySerial(t, s, p, 335, obj, 0, "0|1", serial) != "" || !p.entry.HasWindow(obj, 335) || v.login.State.Gold != 440 {
			t.Fatal("stale purchase", serial)
		}
	}
	check(shopReply(t, s, p, 335, obj, 2, ""), next)
	menuID := p.entry.ShopSerial()
	check(shopReply(t, s, p, 333, obj, 0, "2"), menuID)
	sale := p.entry.ShopSerial()
	send("hi")
	shopReply(t, s, p, 333, obj, 0, "2")
	if shopReplySerial(t, s, p, 334, obj, 0, "9|1", sale) != "" || !p.entry.HasWindow(obj, 334) || v.login.State.Gold != 440 {
		t.Fatal("old sale consumed reopened window")
	}
	current := p.entry.ShopSerial()
	rejected := shopReply(t, s, p, 334, obj, 0, "27|1")
	check(rejected, current)
	if strings.Contains(rejected, "|refresh") || v.login.State.Gold != 440 {
		t.Fatal("rejected sale", rejected)
	}
}

func TestNPCDialogue(t *testing.T) {
	s, v, n, send := shopFixture(t)
	p := s.links[0]
	obj := int32(n.Object.Number())
	reply := func(seq, button int32, text string) string { return shopReply(t, s, p, seq, obj, button, text) }
	n.State.Dir = 2
	if strings.Contains(send("hi"), "BZ ") {
		t.Fatal("back turned")
	}
	n.State.Dir = 6
	if !strings.Contains(send("hi"), "welcome") || !p.entry.HasWindow(obj, 333) {
		t.Fatal("menu")
	}
	if shopReply(t, s, p, 333, obj+1, 0, "1") != "" || reply(333, 4, "1") != "" || !p.entry.HasWindow(obj, 333) {
		t.Fatal("forged")
	}
	if out := reply(333, 0, "1"); !strings.Contains(out, "buy") || !strings.Contains(out, "101|60|") || !p.entry.HasWindow(obj, 335) {
		t.Fatal(out)
	}
	if !strings.Contains(reply(335, 2, ""), "welcome") || !strings.Contains(reply(333, 0, "2"), "sell") || !p.entry.HasWindow(obj, 334) {
		t.Fatal("return and sell")
	}
	reply(334, 2, "")
	reply(333, 2, "")
	if reply(333, 0, "1") != "" {
		t.Fatal("cancel")
	}
	send("hi")
	p.entry.ChangeScene(session.Scene{Floor: 2})
	if reply(333, 0, "1") != "" {
		t.Fatal("scene")
	}
	p.entry.ChangeScene(p.recipient.Scene)
	send("hi")
	v.login.State.X, p.recipient.X = 39, 39
	s.world.Objects.Move(v.presence.Object, cell(p))
	if reply(333, 0, "1") != "" {
		t.Fatal("distance")
	}
	v.login.State.X, p.recipient.X = 40, 40
	s.world.Objects.Move(v.presence.Object, cell(p))
	send("hi")
	if !s.world.ReleaseNPC(n.Object) || reply(333, 0, "1") != "" {
		t.Fatal("expired object")
	}
}
