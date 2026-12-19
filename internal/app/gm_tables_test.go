package app

import (
	"os"
	"path/filepath"
	"strings"
	"testing"

	"github.com/dsc1025/cg-server/internal/resource"
)

func TestGMTableReload(t *testing.T) {
	s, _, send := gmFixture(t)
	d := s.cfg.data
	d.Items = new(resource.Items)
	d.Enemies = new(resource.Enemies)
	d.Progression.UsePlayer, d.Progression.UseParty = true, true
	paths := map[string]string{}
	s.cfg.runtime.Paths = paths
	dir := t.TempDir()
	write := func(key, raw string) {
		t.Helper()
		paths[key] = filepath.Join(dir, key)
		if err := os.WriteFile(paths[key], []byte(raw), 0600); err != nil {
			t.Fatal(err)
		}
	}
	area := "area" + strings.Repeat("\t1", 33)
	write("tech_areafile", area)
	for _, tc := range []struct{ cmd, key, raw, reply string }{
		{"resettecharea", "techareafile", area, "reset techarea OK"},
		{"resetmsg", "msgtxtfile", "123\t新消息", "reset msg OK"},
		{"resetbadmsg", "badmsgtxtfile", "0\t特殊消息", "reset badmsg OK"},
		{"resetsuit", "suitfile", "1" + strings.Repeat("\t1", 39), "resetsuit: ok"},
		{"resetheadcover", "headcoverlistfile", "7\t15", "resetheadcover: ok"},
		{"resetexp", "explistfile", "0\n123\n", "resetexp: ok"},
		{"resetenemyexp", "enemyexplistfile", "0\n456\n", "resetenemyexp: ok"},
		{"resetpartyexp", "partyexplistfile", "777\t555", "resetpartyexp: ok"},
		{"resetenemyai", "enemyaifile", "22" + strings.Repeat("\t3", 40), "reset EnemyAi OK"},
		{"resetrss", "rssfile", "33" + strings.Repeat("\t4", 31), "reset rss OK"},
		{"resetgenebox", "geneboxratefile", "10\t20\n30\t40", "resetgenebox OK"},
	} {
		write(tc.key, tc.raw)
		want := textPacket("Zd", tc.reply)
		if tc.cmd == "resetgenebox" {
			want = textPacket("Zd", "Rate 30   Wait 40") + textPacket("Zd", "Rate 10   Wait 20") + want
		}
		cmd := "[" + tc.cmd + "]"
		if got := send(cmd); got != want || d.Raw(tc.key) != tc.raw {
			t.Fatal(cmd, got, d.Raw(tc.key))
		}
		write(tc.key, "\xff")
		if got := send(cmd); !strings.Contains(got, "failed") || d.Raw(tc.key) != tc.raw {
			t.Fatal("invalid", cmd, got)
		}
		paths[tc.key] = filepath.Join(dir, "missing")
		if got := send(cmd); !strings.Contains(got, "failed") || d.Raw(tc.key) != tc.raw {
			t.Fatal("missing", cmd, got)
		}
	}
	if len(d.Areas) != 2 || d.Messages[123] != "新消息" || d.BadMessages[0] != "特殊消息" || len(d.Crafting.Suits) != 1 || d.Appearance.Covers[7] != 15 || d.Enemies.AI[22][0].Condition != 3 || d.RSS[33][1] != 4 || d.GeneRates[0][1] != 40 {
		t.Fatal("published tables")
	}
	p := &d.Progression
	player, _ := p.Experience(false, 1, 100)
	rate, _ := p.Rate(1, false)
	if player != 123 || p.UseEnemy || p.Enemy[1] != 456 || rate != 555 {
		t.Fatal("progression", p)
	}
	write("techareafile", area+"\n"+area)
	write("tech_areafile", "\x00")
	if got := send("[resettecharea]"); !strings.Contains(got, "failed") || len(d.Areas) != 2 || d.Raw("techareafile") != area {
		t.Fatal("partial areas", got)
	}
	write("msgtxtfile", "125\t修改")
	write("tech_areafile", area)
	s.dungeonBuilds[1] = new(resource.DungeonBuild)
	for _, cmd := range []string{"[resetmsg]", "[resettecharea]"} {
		if got := send(cmd); got != textPacket("Zd", "GM command failed: dungeon generation busy.") {
			t.Fatal(cmd, got)
		}
	}
	if d.Messages[123] != "新消息" || len(d.Areas) != 2 {
		t.Fatal("busy")
	}
	s.dungeonBuilds[1] = nil
	send("[resetmsg]")
	send("[resettecharea]")
	if d.Messages[123] != "" || d.Messages[125] != "修改" || len(d.Areas) != 3 {
		t.Fatal("retry")
	}
}
