package resource

import "strings"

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
