package resource

import (
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
)

const NPCEventDirectory = "data/npc"

func ReadNPCEvent(name string) ([]byte, error) {
	if !filepath.IsLocal(name) || name == "." || strings.Contains(name, "..") ||
		strings.ContainsAny(name, "/\\:|\x00") || len(NPCEventDirectory)+1+len(name) >= 1024 {
		return nil, fmt.Errorf("NPC event %q: %w", name, os.ErrInvalid)
	}
	return ReadText(filepath.Join(NPCEventDirectory, name))
}

func (n NPC) EventSource() ([]byte, error) {
	if n.TypeName() != "Event" {
		return nil, fmt.Errorf("NPC %d (%s): %w", n.Fields[1], n.TypeName(), os.ErrInvalid)
	}
	b, err := ReadNPCEvent(n.Argument)
	if err != nil {
		return nil, fmt.Errorf("NPC %d %q at %v: %w", n.Fields[1], n.Name, n.Position(), err)
	}
	return b, nil
}

var npcTypes = [...]string{"Warp", "Jobsmaster", "Skillmaster", "Skillmasterd", "TownPeople", "Boltac",
	"Itemshop", "Healer", "Event", "StandEnemy", "BossBox", "Pilot", "SimpleTrade",
	"MineMaster", "Windowman", "Itemshop2", "Itemshop3", "Windowhealer", "HouseMaster",
	"HouseWarp", "Injurydoctor", "Dengon", "Judgeman", "Repairman", "Bankman",
	"Billboard", "Techshop", "Titleman", "Spiritman", "Brushman", "DuelRanking",
	"Timecard", "GoldRanking", "Disemployment", "Charm", "Mic", "Petshop", "Equipman",
	"Windowhealer2", "HouseWarp2", "Dust", "WatchEvent", "ItemCount", "GuildNew",
	"GuildDel", "GuildWarp", "GldMonMaster", "SEPlay", "WatchEx", "ItemBox",
	"GuildMonster", "FoodBox", "DustBox", "orthopedist", "ItemboxEX", "guildtax",
	"PlayerSearch", "Vehicle", "TechshopEX", "exchanger", "replaceGM"}

type NPC struct {
	Type     int
	Name     string
	Fields   [22]int32
	Argument string
}

func (n NPC) Position() Point {
	return Point{Location{int(n.Fields[5]), uint32(n.Fields[6])}, int(n.Fields[7]), int(n.Fields[8])}
}

func (n NPC) DisplayName() string { return clip(n.Name, 31) }

func (n NPC) ShopProducts(limit int) []int32 {
	var ids []int32
	arg := n.Argument
	for range 57 {
		_, arg, _ = strings.Cut(arg, "|")
	}
	for arg != "" && len(ids) < limit {
		token, rest, _ := strings.Cut(arg, "|")
		id := decimal(token)
		if len(token) >= 256 || id == -1 {
			break
		}
		ids = append(ids, id)
		arg = rest
	}
	return ids
}

func (n NPC) Arguments(v []int32) {
	for i, token := range strings.SplitN(n.Argument, "|", len(v)+1) {
		if i == len(v) {
			break
		}
		v[i] = decimal(clip(token, 127))
	}
}

func (n NPC) ArgumentGroup(index int, values []int32) int {
	arg := n.Argument
	for range index {
		_, rest, ok := strings.Cut(arg, "|")
		if !ok {
			return 0
		}
		arg = rest
	}
	group, _, _ := strings.Cut(arg, "|")
	group = clip(group, 4095)
	for i := range values {
		part, rest, more := strings.Cut(group, ",")
		token := strings.TrimLeft(clip(part, 127), " \t\r\n\v\f")
		end := 0
		if len(token) > 0 && (token[0] == '-' || token[0] == '+') {
			end++
		}
		for end < len(token) && token[end] >= '0' && token[end] <= '9' {
			end++
		}
		v, _ := strconv.ParseInt(token[:end], 10, 32)
		values[i] = int32(v)
		if !more {
			return i + 1
		}
		group = rest
	}
	return len(values)
}

func (n NPC) FixedKind() int32 {
	if n.Fields[7] != n.Fields[9] || n.Fields[8] != n.Fields[10] {
		return 0
	}
	switch n.TypeName() {
	case "Warp":
		return 7
	case "Itemshop2":
		return 25
	case "Event":
		return 29
	case "StandEnemy":
		return 40
	case "BossBox":
		return 41
	case "Pilot":
		return 42
	case "MineMaster":
		return 44
	case "HouseMaster":
		return 45
	case "HouseWarp2":
		return 46
	}
	return 0
}

func (n NPC) TypeName() string {
	if n.Type < 0 || n.Type >= len(npcTypes) {
		return ""
	}
	return npcTypes[n.Type]
}
func parseNPC(line string) (NPC, bool) {
	f := strings.SplitN(line, "\t", 26)
	if len(f) < 25 {
		return NPC{}, false
	}
	for i, name := range npcTypes {
		if !strings.EqualFold(name, f[0]) {
			continue
		}
		n := NPC{Type: i, Name: clip(f[1], 63), Argument: clip(f[24], 16383)}
		columns(f[2:24], n.Fields[:])
		for j := 7; j <= 10; j++ {
			if n.Fields[j] < 0 {
				n.Fields[j] = -n.Fields[j]
			}
		}
		return n, true
	}
	return NPC{}, false
}
func (a *ActiveDungeons) NPCs(group int, k DungeonKey) []NPC {
	r := a.static
	if group == 1 {
		r = a.active[k]
	}
	out := make([]NPC, 0, len(r.NPC))
	for _, line := range r.NPC {
		if n, ok := parseNPC(line); ok {
			out = append(out, n)
		}
	}
	return out
}
