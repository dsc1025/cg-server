package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
)

func TestLotteryFastModes(t *testing.T) {
	keys := [...]string{"lotterygoldfastmode", "lotterypetfastmode", "lotteryitemfastmode"}
	for mask := range 8 {
		settings := config.Primary{}
		for i, key := range keys {
			if mask&(1<<i) != 0 {
				settings[key] = "1"
			}
		}
		for kind, handlers := range [3][2]string{{"IuLG", "ITEM_useLotteryGold"}, {"IuLP", "ITEM_useLotteryPet"}, {"IuLI", "ITEM_useLotteryItem"}} {
			handler := handlers[mask%2]
			t.Run(handler, func(t *testing.T) {
				s, v, use := cardFixture(t, handler)
				s.cfg.runtime.Rules = settings.Rules(s.cfg.setup)
				v.login.State.ItemLimit = 9
				ticket := v.login.Items[8]
				old := v.presence.Items[0]
				ticket.Text[3] = string([]byte{1, 2, 1, 3, 4, 1})
				s.cfg.messages[981], s.cfg.messages[982] = "win%d", "reward%d"
				id := [...]int32{0x4c79, 0x4c7f, 0x4c8f}[kind]
				s.cfg.data.Items = &resource.Items{
					Index:     map[int32]int{id: 0},
					Templates: []resource.Template{{Fields: [79]int32{0: id, 3: 30}}},
				}
				draws := 0
				s.itemRoll = func(lo, hi int) int {
					draws++
					return lo
				}
				status, out := use(100)
				if status != handled || strings.Count(out, "rU ") != 1 {
					t.Fatal(mask, status, out)
				}
				if mask&(1<<kind) == 0 {
					if v.login.Items[8] != ticket || ticket.Fields[71] != 1 || draws != 0 {
						t.Fatal("single reveal", mask, draws)
					}
					return
				}
				want := 1
				if kind == 1 {
					want++
				}
				reward := v.login.Items[8]
				if reward == nil || reward.Fields[0] != id || draws != want || len(v.login.Pets) != 0 ||
					!strings.HasSuffix(out, itemNotice("reward1")) || len(v.presence.Items) != 1 {
					t.Fatal("fast reveal", mask, draws, out)
				}
				if _, live := s.world.Item(old); live {
					t.Fatal("ticket still owned")
				}
				if status, out := use(101); status != handled || out != "" || v.login.Items[8] != reward || draws != want {
					t.Fatal("duplicate reward", mask, out)
				}
			})
		}
	}
}

func TestLotteryPetMissingRandom(t *testing.T) {
	s, v, use := cardFixture(t, "IuLP")
	s.itemRoll = nil
	ticket := v.login.Items[8]
	ticket.Text[3] = string([]byte{1, 2, 1, 3, 4, 1})
	before := *ticket
	if status, out := use(100); status != failed || out != "" || v.login.Items[8] != ticket || *ticket != before {
		t.Fatal(status, out, ticket)
	}
}

func TestLotteryDraws(t *testing.T) {
	for _, tc := range []struct {
		kind, choice int
		id           int32
	}{
		{0, 0, 0x4c7a},
		{1, 0, 0x4c83}, {1, 1, 0x4c84}, {1, 2, 0x4c85}, {1, 3, 0x4c86},
		{2, 0, 0x4c90},
	} {
		for _, fast := range []bool{false, true} {
			s := &server{}
			s.cfg.messages = map[int32]string{975: "A", 988: "B", 995: "C", 981: "win%d", 982: "reward%d"}
			base := [...]int32{974, 987, 994}[tc.kind]
			s.cfg.messages[base], s.cfg.messages[base+2], s.cfg.messages[base+3] = "X", "Y", "Z"
			s.cfg.data = &resource.Data{Items: &resource.Items{
				Index:     map[int32]int{tc.id: 0},
				Templates: []resource.Template{{Fields: [79]int32{0: tc.id}}},
			}}
			draws := 0
			s.itemRoll = func(low, high int) int {
				draws++
				if tc.kind == 1 && draws == 1 {
					if low != 0 || high != 3 {
						t.Fatal(low, high)
					}
					return tc.choice
				}
				if low != 1 || high != 100 {
					t.Fatal(low, high)
				}
				return 1
			}
			ticket := &character.Item{}
			ticket.Fields[70], ticket.Text[3] = 1, string([]byte{2, 1, 2, 3, 4, 2})
			l := &character.Login{Items: []*character.Item{nil, ticket}}
			if !fast {
				for i := int32(1); i <= 5; i++ {
					if msg, ok := s.drawLottery(l, 1, tc.kind, 100, false); !ok || msg != "" || ticket.Fields[71] != i || l.Items[1] != ticket || draws != 0 {
						t.Fatal(tc, i, draws)
					}
				}
			}
			msg, ok := s.drawLottery(l, 1, tc.kind, 100, fast)
			reward := l.Items[1]
			want := 1
			if tc.kind == 1 {
				want++
			}
			text := [...]string{"AXAYZA", "BXBYZB", "CXCYZC"}[tc.kind]
			if !ok || msg != itemNotice("reward2") || draws != want || reward == nil || reward.Fields[0] != tc.id || reward.Text[0] != "win2" || reward.Text[2] != text || l.Items[0] != nil {
				t.Fatal(tc, fast, draws, msg, reward)
			}
		}
	}
}

func TestLotteryEnd(t *testing.T) {
	s := &server{}
	s.cfg.messages = map[int32]string{983: "end", 982: "reward%d"}
	ticket := &character.Item{}
	ticket.Fields[70], ticket.Text[3] = 6, string([]byte{1, 2, 3, 4, 5, 6})
	l := &character.Login{Items: []*character.Item{ticket}}
	if msg, ok := s.drawLottery(l, 0, 0, 100, true); !ok || msg != "" || l.Items[0] != ticket || ticket.Fields[71] != 6 || ticket.Text[0] != "end" {
		t.Fatal("losing ticket")
	}
	if _, ok := s.drawLottery(l, 0, 0, 100, true); !ok || l.Items[0] != nil {
		t.Fatal("completed ticket")
	}
	l.Items[0] = ticket
	ticket.Fields[70], ticket.Fields[71] = 1, 5
	s.itemRoll = func(int, int) int { return 4 }
	if _, ok := s.drawLottery(l, 0, 1, 100, false); ok {
		t.Fatal("invalid pet choice")
	}
	ticket.Fields[71] = 5
	if msg, ok := s.drawLottery(l, 0, 2, 100, false); !ok || msg != itemNotice("reward2") || l.Items[0] != nil {
		t.Fatal("missing reward template")
	}
}
