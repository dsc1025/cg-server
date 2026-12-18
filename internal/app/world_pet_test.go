package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/messages"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
)

func TestEntryPetPackets(t *testing.T) {
	d := new(resource.Data)
	d.Crafting = &resource.Crafting{Limits: [][2]int32{{123, 10}}}
	d.Skills = &resource.Skills{TechIndex: map[int32]int{10: 0, 20: 1}, JobIndex: map[int32]int{1: 0}, SkillIndex: map[int32]int{71: 0}, Skills: []resource.Skill{{Fields: [18]int32{3: 3}}}, Techs: []resource.Tech{{Text: [3]string{"火球"}, Fields: [12]int32{10, 6, 4: 3, 5: 7, 8: 12}}, {Text: [3]string{"", "", "AR:500"}, Fields: [12]int32{20, 0, 71, 1}}}}
	d.Messages = resource.Messages{6: "魔 法"}
	p := &character.Pet{Fields: [73]int32{3, 100, 8: 1, 11: 155, 42: 2}, Skills: [10]int32{2: 10}, Sequences: [10]int32{2: 5}, Text: [5]string{"小 龙", "龙", "alice"}, Capacity: 2000}
	l := &character.Login{State: character.State{CDKey: "alice", Level: 10, MainJob: 1, PetSequences: [5]int32{2: 77}}, Pets: map[int]*character.Pet{2: p}, Skills: []character.Skill{{ID: 71, Techs: []int32{20}}}}
	v := inventoryView{settings{data: d, messages: messages.Catalog{494: "等级", 889: "%s", 948: "帽", 962: "%d/%d %d:%d"}}, l, 100}
	p.Equipment[1] = &character.Item{Fields: [79]int32{123, 19, 3: 56, 10: 1, 11: 1, 63: 1, 68: 2}, Text: [13]string{1: "帽|子"}, Enabled: true}
	got, err := entryPets(l, d, 130, nil, v.petRecord)
	lines := strings.Split(strings.TrimSuffix(got, "\n"), "\n")
	if err != nil || len(lines) != 9 || !strings.HasPrefix(lines[0], "IsSy 2 1|100|0|0|0|0|0|0|16|1|") || !strings.Contains(lines[0], "|1|小\\S龙|龙|") || !strings.HasSuffix(lines[1], "|77|0|2000|5| ") || lines[2] != "OBee 2 2|10|火球|魔\\S法|6|3|7|5| " || lines[3] != "iKe 2 0||||||||||||| " || !strings.HasPrefix(lines[4], "iKe 2 1|帽\\\\z子|") || lines[8] != "sA 2 2 " {
		t.Fatal(err, got)
	}
	v.now = 200
	v.petRecord(p, 1)
	if p.Equipment[1].Fields[69] != 700 {
		t.Fatal("timer restarted")
	}
	d.Messages[6] = strings.Repeat("x", 1024)
	if got, err = entryPets(l, d, 130, nil, v.petRecord); err == nil || got != "" {
		t.Fatal("partial pet stream")
	}
}
func TestItemWire(t *testing.T) {
	d := new(resource.Data)
	d.Skills = new(resource.Skills)
	d.Crafting = new(resource.Crafting)
	l := &character.Login{State: character.State{CDKey: "a", ItemLimit: 28}, Items: make([]*character.Item, 28)}
	l.Items[8] = &character.Item{Fields: [79]int32{42, 1, 3: 0, 4: 1, 5: 1, 9: 3, 10: 10}, Text: [13]string{"?", "", "a,b"}}
	v := inventoryView{settings{data: d}, l, 30}
	got, err := v.inventory()
	if err != nil || got != "rU 8|?|5||20043|8|0|0|0|256|42|0|3|a\\\\cb \n" {
		t.Fatal(got, err)
	}
}
