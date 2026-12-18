package character

import (
	"errors"
	"slices"
	"strings"
	"unicode/utf8"
)

var creationImages = [...]int32{100002, 100008, 100014, 100020, 100027, 100033, 100039, 100045,
	100052, 100058, 100064, 100070, 100077, 100083, 100089, 100095,
	100102, 100108, 100114, 100120, 100127, 100133, 100139, 100145,
	100152, 100158, 100164, 100170, 100252, 100258, 100264, 100270,
	100277, 100283, 100289, 100295, 100302, 100308, 100314, 100320,
	100327, 100333, 100339, 100345, 100352, 100358, 100364, 100370,
	100377, 100383, 100389, 100395, 100402, 100408, 100414, 100420,
	106002, 106008, 106014, 106020, 106027, 106033, 106039, 106045,
	106252, 106258, 106264, 106270, 106277, 106283, 106289, 106295,
	106052, 106058, 106064, 106070, 106077, 106083, 106089, 106095,
	106102, 106108, 106114, 106120, 106127, 106133, 106139, 106145,
	106152, 106158, 106164, 106170, 106302, 106308, 106314, 106320,
	106327, 106333, 106339, 106345, 106352, 106358, 106364, 106370,
	106377, 106383, 106389, 106395, 106402, 106408, 106414, 106420,
	105002, 105008, 105014, 105020, 105027, 105033, 105039, 105045,
	105052, 105058, 105064, 105070, 105077, 105083, 105089, 105095,
	105102, 105108, 105114, 105120, 105127, 105133, 105139, 105145,
	105152, 105158, 105164, 105170, 105252, 105258, 105264, 105270,
	105277, 105283, 105289, 105295, 105302, 105308, 105314, 105320,
	105327, 105333, 105339, 105345, 105352, 105358, 105364, 105370,
	105377, 105383, 105389, 105395, 105402, 105408, 105414, 105420,
	110352, 110358, 110364, 110370, 105502, 105508, 105514, 105520,
	105527, 105533, 105539, 105545, 104402, 104408, 104414, 104420,
	104432, 104438, 104444, 104450, 104462, 104468, 104474, 104480,
	104492, 104498, 104504, 104510, 120102, 120108, 120114, 120120,
	120126, 120132, 120138, 120144}

type Creation struct {
	Name   string
	Fields [12]int32
}
type CreationOptions struct {
	ItemLimit, WalkInterval, Power, Dex, Intelligence, Charm, Fame int32
	Debugger                                                       bool
}
type Crystal struct {
	Fields [79]int32
	Text   [13]string
}

var ErrCreation = errors.New("create error\n")

func (c Creation) Validate() error {
	switch {
	case len(c.Name) == 0:
		return errors.New("0 length name\n")
	case !utf8.ValidString(c.Name) || strings.IndexByte(c.Name, 0) >= 0:
		return errors.New("Invalid UTF-8 charname\n")
	case len(c.Name) > 31:
		return errors.New("Too long charname\n")
	case strings.ContainsAny(c.Name, "\\|"):
		return errors.New("inside delimiter\n")
	case !slices.Contains(creationImages[:], c.Fields[1]):
		return errors.New("")
	}
	invalid := errors.New("option data is invalid\n")
	sum := int32(0)
	for _, n := range c.Fields[3:8] {
		if n < 0 || n > 15 {
			return invalid
		}
		sum += n
	}
	if sum != 30 {
		return invalid
	}
	e := c.Fields[8:]
	sum = 0
	for _, n := range e {
		if n < 0 || n > 10 {
			return invalid
		}
		sum += n
	}
	if sum != 10 || e[0]*e[2] != 0 || e[1]*e[3] != 0 {
		return invalid
	}
	return nil
}
func (c Creation) Initial(account AccountID, o CreationOptions, item Crystal, now uint32) (State, Crystal, error) {
	if err := c.Validate(); err != nil {
		return State{}, Crystal{}, err
	}
	if len(account) == 0 || len(account) > 31 || item.Fields[0] != 9200 {
		return State{}, Crystal{}, ErrCreation
	}
	f := c.Fields
	s := State{WhichType: 1, BaseImageNumber: f[1], BaseBaseImageNumber: f[1], Dir: 5, Level: 1, HP: 1<<31 - 1, ForcePoint: 1<<31 - 1,
		Vital: f[3] * 100, Str: f[4] * 100, Tough: f[5] * 100, Quick: f[6] * 100, Magic: f[7] * 100,
		ItemLimit: o.ItemLimit, WalkInterval: o.WalkInterval, DataPlaceNumber: f[0], MainJob: 1, JobAncestry: -1, FaceImageNumber: f[2],
		Power: o.Power, Dex: o.Dex, Intelligence: o.Intelligence, Charm: o.Charm, Fame: o.Fame, IndexOfEqTitle: -1, DefaultPet: -1,
		MaxPoolPetHaveLimit: 5, MaxPoolItemHaveLimit: 10, DuelPoint: 100, LastSaveTime: int32(now), Name: c.Name, CDKey: string(account), GuildID: -1, TitleID: -1, Sequence: -1}
	for _, n := range f[3:8] {
		s.AllocPoint = s.AllocPoint<<6 | n
	}
	if o.Debugger {
		s.Debugger = 1
	}
	for i := range s.PetSequences {
		s.PetSequences[i] = -1
	}
	for i := range s.Titles {
		s.Titles[i], s.TitleMakerIDs[i] = -1, -1
	}
	images := [4][10]int32{{27536, 27536, 27536, 27536, 27513, 27526, 27526, 27526, 27526, 27511}, {27539, 27539, 27539, 27539, 27516, 27529, 27529, 27529, 27529, 27510}, {27538, 27538, 27538, 27538, 27515, 27528, 27528, 27528, 27528, 27508}, {27537, 27537, 27537, 27537, 27514, 27527, 27527, 27527, 27527, 27509}}
	e := f[8:]
	slot, element := 0, 3
	for i, n := range e {
		if n != 0 {
			if slot == 0 || i == 3 && e[0] != 0 {
				element = i
			}
			item.Fields[32+slot] = int32(i + 1)
			item.Fields[34+slot] = n * 10
			slot++
		}
	}
	item.Fields[1] = images[element][e[element]-1]
	item.Fields[63] = 1
	return s, item, nil
}
