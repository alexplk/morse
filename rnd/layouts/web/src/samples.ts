export interface Sample {
  id: string;
  name: string;
  text: string;
}

export const SAMPLES: Sample[] = [
  {
    id: 'pangram',
    name: 'Pangram',
    text: 'The quick brown fox jumps over the lazy dog',
  },
  {
    id: 'prose',
    name: 'English prose',
    text:
      'A small keypad has to do a lot with very few keys. Every letter is a short pattern of dots and dashes, ' +
      'and the layout decides how many presses each pattern takes and which fingers do the work. ' +
      'Common letters such as e, t, a, o, i and n should be quick and comfortable, while rare ones can afford ' +
      'an extra stroke. The goal is a layout that feels natural after a week of practice and still makes sense ' +
      'when you are tired, walking, or typing with one hand in your pocket.',
  },
  {
    id: 'words',
    name: 'Common words',
    text:
      'the of and to a in is you that it he was for on are as with his they I at be this have from or one had by ' +
      'word but not what all were we when your can said there use an each which she do how their if will up other ' +
      'about out many then them these so some her would make like him into time has look two more write go see ' +
      'number no way could people my than first water been call who oil its now find long down day did get come ' +
      'made may part',
  },
  {
    id: 'qso',
    name: 'Ham QSO',
    text:
      'CQ CQ CQ DE N0CALL N0CALL K ' +
      'N0CALL DE K1ABC K1ABC GM OM TNX FER CALL UR RST 579 579 NAME JO JO QTH BOSTON BOSTON HW CPY BK ' +
      'R R TNX JO UR RST 599 NAME SAM QTH DENVER RIG 5W ANT DIPOLE WX SUNNY 20C BK ' +
      'FB SAM TNX FER QSO 73 ES GL SK',
  },
  {
    id: 'alphabet',
    name: 'Alphabet + digits',
    text: 'A B C D E F G H I J K L M N O P Q R S T U V W X Y Z 0 1 2 3 4 5 6 7 8 9',
  },
];
