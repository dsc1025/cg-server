package game

import (
	"strings"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
)

func TestBattleSceneWire(t *testing.T) {
	b, d, l := orderFixture(t, physicalRoll)
	l.State.Name = strings.Repeat("灵", 9) + "|,\\\n"
	l.State.BaseBaseImageNumber = 100002
	l.Items = []*character.Item{nil, nil, {Enabled: true}}
	a := &b.Entry(1).Actor
	a.TypeState, a.treatmentImage = 2, 0x999
	b.MagicFlags, b.MagicDuration = 8, 1
	const positions = "0|灵灵灵灵灵灵灵灵灵\\z\\c\\y\\n|999|186A3|0|64|64|32|32|4|0|FFFFFFFF|A||0|0|0|32|64|0|0|0|0|FFFFFFFF|"
	for _, watch := range []bool{true, true, false, true} {
		prefix := "C|0|"
		if watch && b.MagicDuration == 1 {
			prefix = "C|8|"
		}
		if got := b.Scene(d, 0, watch); got != prefix+positions {
			t.Fatalf("watch %v got %q want %q", watch, got, prefix+positions)
		}
	}
	a.TypeState = 0
	l.SetBattleSubstitute(&character.Login{State: character.State{BaseBaseImageNumber: 0x777}})
	a.copyTurns = 2
	if got := b.Scene(d, 0, false); got != "C|0|"+strings.Replace(positions, "999", "777", 1) {
		t.Fatal(got)
	}
}
