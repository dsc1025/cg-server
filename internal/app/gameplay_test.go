package app

import (
	"slices"
	"strconv"
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
)

func gameplayRouter(s *server) router {
	s.route.handlers = reports(&s.policy, "", s.logout)
	s.registerGameplay()
	return s.route
}

func gameplayFixture(t *testing.T) *server {
	t.Helper()
	s, _, _ := gmFixture(t)
	gameplayRouter(s)
	return s
}

func traceGameplay(s *server, op string, calls *[]string) {
	for _, name := range candidates(op) {
		h := s.route.handlers[name]
		s.route.handlers[name] = func(q request) (outcome, []byte) {
			*calls = append(*calls, name)
			return h(q)
		}
	}
}

func TestGameplayWindows(t *testing.T) {
	for _, tc := range []struct {
		seq  int32
		name string
	}{
		{2, "watch_window"}, {5, "watch_window"}, {369, "watch_window"}, {3, "party_window"}, {4, "party_window"},
		{388, "guild_window"}, {389, "guild_window"}, {370, "shovel_window"}, {20, "profile_window"},
		{333, "npc_window"}, {334, "npc_window"}, {335, "npc_window"}, {326, "npc_window"}, {339, "bank_window"},
	} {
		t.Run(tc.name, func(t *testing.T) {
			s := gameplayFixture(t)
			p := s.links[0]
			var calls []string
			traceGameplay(s, "xD", &calls)
			if !p.entry.OpenWindow(7, tc.seq, 2, 0) {
				t.Fatal("window")
			}
			submit := func(object int32) {
				t.Helper()
				line := Numbers("xD", 40, 30, tc.seq, object, 0)
				if tc.seq >= 333 && tc.seq <= 335 {
					line = strings.TrimSuffix(line, "\n") + strconv.FormatUint(p.entry.ShopSerial(), 10) + " 1 \n"
				}
				status, _ := s.route.route(p.entry, p.owner, []byte(line), time.Unix(100, 0))
				if status != handled {
					t.Fatal(tc.seq, status, calls)
				}
			}
			submit(8)
			if len(calls) != 0 || !p.entry.HasWindow(7, tc.seq) {
				t.Fatal("wrong object")
			}
			submit(7)
			submit(7)
			chain := candidates("xD")
			if !slices.Equal(calls, chain[:slices.Index(chain, tc.name)+1]) || p.entry.HasWindow(7, tc.seq) {
				t.Fatal(tc.seq, calls)
			}
		})
	}
}

func TestGameplayMapEvents(t *testing.T) {
	s := gameplayFixture(t)
	p := s.links[0]
	var calls []string
	traceGameplay(s, "pg", &calls)
	m := s.cfg.data.FindMap(resource.Location{Floor: 2})
	m.Extension = []byte{1}
	m.Tiles, m.Collision, m.Objects = make([]uint16, 10000), make([]uint16, 10000), make([]uint16, 10000)
	if _, ok := s.world.Objects.Add(game.Object{Fields: [12]int32{0: 4, 3: 41, 4: 30, 5: 1, 7: 2, 8: 15, 9: 16}}); !ok {
		t.Fatal("exit")
	}
	for _, tc := range []struct {
		event, success int32
		want           string
	}{
		{11, 0, "warp_event house_event"}, {3, 0, "warp_event"}, {10, 1, "warp_event"},
	} {
		calls = nil
		status, b := s.route.route(p.entry, p.owner, []byte(Numbers("pg", tc.event, 37, 40, 30, 2)), time.Unix(100, 0))
		if status != handled || string(b) != Numbers("EZ", 37, tc.success) || strings.Join(calls, " ") != tc.want {
			t.Fatal(tc, status, string(b), calls)
		}
	}
	if cell(p) != (game.Cell{Floor: 2, X: 15, Y: 16}) || s.observer(p) == nil {
		t.Fatal(cell(p))
	}
}

func TestGameplayRoutes(t *testing.T) {
	routes := map[string]string{
		"xD": "watch_window party_window guild_window shovel_window profile_window npc_window bank_window",
		"pg": "warp_event house_event",
		"rh": "bank_page", "LaR kza": "profile_query", "Ak": "item_activation", "iVfo": "item_use", "sM": "skill", "dcMv": "client_flags",
		"QeuC aiAb suI OU ixH": "trade_targets", "Cpa": "pet_equipment", "LKQy": "pet_states", "Ukuy": "pet_swap", "FvWm": "pet_drop", "QpfE": "item_drop", "woz": "gold_drop", "zA": "walk", "fIM": "pickup",
		"HJQp": "pet_skill_order", "Noeb": "skill_order", "MIS klF": "character_parameter", "ih": "position", "ACwB": "own_title", "zGp tj": "title", "ycX": "pet_name", "IHw kjSK": "growth",
		"eL NgMy Rg": "battle_command", "ik IMv": "watch_start", "zn": "party", "JMh": "stall_end", "ylGN": "stall_start", "ElVN": "stall_browse", "wAo": "stall_purchase",
		"PfqV rMsv": "pet_mail", "FPkR": "addressbook_remove", "vcAz": "addressbook_exchange", "uId CV": "mail", "fS": "recipe_list", "CZ": "guild_roster", "dbQC": "guild_remove", "XIsR": "guild_leave", "nkda": "guild_dissolution", "npzi": "guild_invite", "uHb": "guild_member_title", "GY": "guild_title", "Ufm": "guild_metadata",
		"GH": "profile_mail", "wD": "profile_contact_remove", "lz": "profile_visibility", "Ot": "profile_update", "HoW": "profile_categories", "TLKH": "profile_detail", "BG": "item_stamp", "lO": "login_gate", "uSr": "chat", "yi SWITM SWITMP SWITMP2 SWITMM": "inventory", "iET McVa as mjCv": "item_targets", "UUN": "map",
	}
	seen := map[string]bool{}
	for ops, names := range routes {
		chain := strings.Fields(names)
		for _, op := range strings.Fields(ops) {
			t.Run(op, func(t *testing.T) {
				s := gameplayFixture(t)
				if !slices.Equal(candidates(op), chain) {
					t.Fatal(candidates(op), chain)
				}
				var calls []string
				for _, name := range chain {
					h := s.route.handlers[name]
					if h == nil {
						t.Fatal("missing", name)
					}
					seen[name] = true
					s.route.handlers[name] = func(q request) (outcome, []byte) { calls = append(calls, name); return h(q) }
				}
				p := s.links[0]
				now := time.Unix(100, 0)
				early := session.NewTable(6, "", 5).Attach("peer", 0, false)
				if status, b := s.route.route(early, p.owner, []byte(op+" 0 0 0 0 0 0 \n"), now); status != handled || len(b) != 0 || len(calls) != 0 {
					t.Fatal("early", status, calls)
				}
				status, _ := s.route.route(p.entry, p.owner, []byte(op+"\n"), now)
				if op == "xD" {
					if status != failed || len(calls) != 0 {
						t.Fatal("window validation", status, calls)
					}
					return
				}
				want := handled
				if op == "pg" || op == "lO" {
					want = failed
				}
				if status != want || !slices.Equal(calls, chain) {
					t.Fatal("short", calls, status)
				}
			})
		}
	}
	s := gameplayFixture(t)
	for name := range s.route.handlers {
		if !seen[name] && !slices.Contains([]string{"logout", "client_clock", "client_timing", "client_report"}, name) {
			t.Error("missing replay", name)
		}
	}
}
