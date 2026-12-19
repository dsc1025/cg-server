package app

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
)

func TestGMAlbum(t *testing.T) {
	s, v, send := gmFixture(t)
	s.cfg.setup.Numbers = map[string]int32{"albumversion": 7}
	s.cfg.data.Enemies = &resource.Enemies{Bases: []resource.EnemyBase{{Name: "火兽", Fields: [45]int32{32: 959}}}}
	a := &v.login.State
	a.Album = [32]int32{}
	for _, cmd := range []string{"entryalbum 960 1", "setalbumflg 0 1", "setalbumflg 1025 1", "setallalbumflg 2147483648"} {
		if send("["+cmd+"]") != textPacket("Zd", "GM command failed: invalid album ID or flag.") || a.Album != [32]int32{} {
			t.Fatal(cmd)
		}
	}
	if got := send("[entryalbum 959 -1]"); got != textPacket("Ilz 7", strings.Repeat("0|", 29)+"1073741824|")+textPacket("Zd", "Album 959 火兽 registered. ok") {
		t.Fatal(got)
	}
	send("[setalbumflg 1024 1]")
	send("[setalbumflg 960 1]")
	if got := send("[infoalbum]"); got != textPacket("Zd", "959 ")+textPacket("Zd", "Album IDs queued: 1. ok") {
		t.Fatal(got)
	}
	send("[setallalbumflg 1]")
	if a.Album[29] != -1 || a.Album[30] != 0 || a.Album[31] != -2147483648 {
		t.Fatal(a.Album)
	}
	send("[setallalbumflg 0]")
	if a.Album[29] != 0 || a.Album[31] != -2147483648 {
		t.Fatal(a.Album)
	}
}
func TestGMRecipe(t *testing.T) {
	s, v, send := gmFixture(t)
	a := &v.login.State
	a.Recipes = [64]int32{}
	d := s.cfg.data
	d.Crafting = &resource.Crafting{RecipeIndex: map[int32]int{2047: 0}, Recipes: []resource.Recipe{{Fields: [14]int32{0: 2047, 4: 42, 5: 100, 6: 42, 9: 25, 10: 1, 11: 3}}}}
	for _, cmd := range []string{"setrecipeflg 2048 1", "setrecipeflg 11 1", "setrecipeflg 2047 2 x"} {
		if send("["+cmd+"]") != textPacket("Zd", "GM command failed: invalid recipe or flag.") {
			t.Fatal(cmd)
		}
	}
	if send("[setrecipeflg 2047 1]") != textPacket("Zd", "Recipe 2047: on.") || !knowsRecipe(a, 2047) {
		t.Fatal("last")
	}
	a.Recipes[0] = 1023
	if got := send("[inforecipe]"); got != textPacket("Zd", "0 1 2 3 4 5 6 7 8 9 ")+textPacket("Zd", "2047 ")+textPacket("Zd", "Recipe IDs queued: 11. ok") {
		t.Fatal(got)
	}
	send("[setrecipeflg 2047 0]")
	if knowsRecipe(a, 2047) {
		t.Fatal("clear")
	}
	s.cfg.messages[1212] = "received %s"
	s.itemRoll = func(lo, hi int) int { return lo }
	d.Items = &resource.Items{Index: map[int32]int{42: 0}, Templates: []resource.Template{{Fields: [79]int32{0: 42, 3: 30, 9: 1, 10: 20, 59: 100}, Text: [13]string{"unknown", "reward"}}}}
	a.ItemLimit = 10
	got := send("[addrecipeitem 2047]")
	it := v.login.Items[9]
	if !strings.HasSuffix(got, textPacket("Zd", "Recipe 2047: 1 material stacks granted (partial material grant).")) || it == nil || it.Fields[9] != 25 || it.Fields[63] != 1 {
		t.Fatal(got, it)
	}
	if got := send("[addrecipeitem 2047]"); got != textPacket("Zd", "Recipe 2047: 0 material stacks granted (material not granted).") {
		t.Fatal(got)
	}
}
