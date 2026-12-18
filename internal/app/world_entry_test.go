package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
)

func TestEntryHeaders(t *testing.T) {
	s := character.State{MapID: 1, Floor: 62, X: 3, Y: 5}
	m := &resource.Map{Width: 10, Height: 11, Extension: []byte{1}, SourceFloor: 4, DungeonID: 9, Sequence: 2, BGM: 12, Name: "村 |港"}
	got := EntryHeader(&s, m, 0, 62, 3, -1, [4]int32{1, 2, 100, -1})
	want := "hPUd successful  \nPudO 0 10 3 -1 \nGmNM 1 10 a b 3 5 9 2 1 c 4 48 \nTeD 村\\S\\\\z港 \nHNP 1|2|100|-1 \n"
	if got != want {
		t.Fatal(got)
	}
	if prepared("旅人|", 7) != "旅人" {
		t.Fatal("fragmented escape")
	}
}
func TestEntryStatusAndTechs(t *testing.T) {
	l := &character.Login{State: character.State{Level: 1, Name: "旅 人", MainJob: 1, JobAncestry: 12}, Skills: []character.Skill{{ID: 2, Level: 1, Sequence: 2}, {ID: -1}}}
	l.Status.Attributes[0] = 1500
	l.Status.Elements[0] = -3
	d := new(resource.Data)
	d.Skills = &resource.Skills{SkillIndex: map[int32]int{2: 0}, JobIndex: map[int32]int{1: 0}, TechIndex: map[int32]int{3: 0}, Jobs: []resource.Job{{Names: [2]string{"游民"}, Fields: [76]int32{1, 10}}}, Skills: []resource.Skill{{Name: "火", Fields: [18]int32{2, 0, 1, 5, 16: 12}}}, Techs: []resource.Tech{{Text: [3]string{"火球"}, Fields: [12]int32{3, 1, 2, 1, 3, 1, 8: 9, 9: 1}}}}
	d.Messages = resource.Messages{1: "火 焰"}
	got, err := CharacterStatus(l, d, 130, false)
	if err != nil || !strings.HasPrefix(got, "aPc 1|0|0|0|0|15|") || !strings.Contains(got, "|16|1|") || !strings.Contains(got, "旅\\S人|| \nUU 1|") {
		t.Fatal(got, err)
	}
	got, err = EntrySkills(l, d)
	if err != nil || got != "jv a 游民 \ncNE 0|2|火|1|0|5|0|0|2|0|100|1||||||||||| \nSc "+strings.Repeat("|", 143)+" \n" {
		t.Fatal(got, err)
	}
	got, err = TechPackets(l, d, 11, 1, nil)
	if err != nil || got != "Rspn 0 火球|火\\S焰|1|4|3|4097| \n" {
		t.Fatal(got, err)
	}
	l.State.Name = strings.Repeat("a", 32)
	if got, err = CharacterStatus(l, d, 130, false); err == nil || got != "" {
		t.Fatal("partial status")
	}
}
