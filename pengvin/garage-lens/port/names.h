#pragma once
#include <cstdint>
// Verified preset name hashes. Zero means the derived name is unconfirmed.
// The last record is the original Venturas portrait.
struct Title { uint32_t label,preset; };
inline constexpr Title titles[]={
 {0x31e9d2b1u,0x0f7cea84u}, // Yago's Elegy
 {0xdb642c35u,0x3f809001u}, // Pixel Elegy
 {0xb7519b45u,0xb3f46357u}, // Drifter Elegy
 {0xfc9af8f0u,0x53aaedf4u}, // Chameleon Elegy
 {0xe18bdd9eu,0xf39a8e8fu}, // Hornet Growler
 {0xa322dfe8u,0x2d44696cu}, // Vanessa's Growler
 {0x1bedbf91u,0x60bdcfcdu}, // Bubblegum Growler
 {0xf08d6594u,0x701f3482u}, // Moses' Sultan
 {0x927d4c8bu,0x9f91b4b6u}, // Andrew Node's Thrax
 {0x477a38c3u,0x6b5cd6bbu}, // Honeycomb Emerus
 {0x8abe74adu,0xc40c688du}, // Purple Drank Emerus
 {0xd3c5fcfbu,0xa5871f08u}, // Royal Ruby Emerus
 {0x6b983daau,0x12bee238u}, // Black Widow Emerus
 {0x492bed15u,0x9cc332fdu}, // Seaspray Emerus
 {0xff27684cu,0x757c3544u}, // 1010 Cheetah
 {0x1b67c324u,0x7bc324cbu}, // Ahol Blista
 {0xe848313cu,0xe7ef6335u}, // Preziosa Cheetah
 {0x84f715e7u,0xc08cd01eu}, // Cherry Bomb Chino
 {0xbcd1d19du,0x01cbdef4u}, // Bareback Cypher
 {0x5d7f4df0u,0xf0a6d024u}, // DriveShaft Devanity
 {0xf8ee2473u,0x52d5b685u}, // Firebug Dominator
 {0xeb5263f4u,0x084b316au}, // Murica Dominator
 {0xa4f08d3du,0x883da9e1u}, // Darkling Dominator
 {0xf82f8592u,0x236436bfu}, // Dragon Gate Furia
 {0x7e7443d4u,0xd6b5257bu}, // Devil's Rope Gauntlet
 {0xe4665baeu,0xdcfa746eu}, // Dolce Vita RSX
 {0x0e217681u,0x9703cc21u}, // Endurance Mamba GT
 {0xc4f61211u,0xe9eca56fu}, // Teniente Manana
 {0xa25230fbu,0x69ac6a85u}, // Ghosts Exposed Parkland
 {0x27521de4u,0xdcad3f31u}, // Bloodbath Phoenix
 {0x9c4b846au,0x6b2e1a88u}, // Nightlight Schafter
 {0xe3d1583bu,0x0302bd72u}, // Rocket Slamvan
 {0xb7df39e7u,0xe39dd5a4u}, // Springtime Sungrazer
 {0x15a35143u,0x6a3806d9u}, // Gold Rush Tempesta
 {0xfb597a37u,0x6d630011u}, // Pink Gin Tulip
 {0x4f12f443u,0x1c1470afu}, // Twinstripe Vigero
 {0x1d3ad543u,0x2427c93du}, // Dante's Vitello
 {0x8de3b215u,0xeb876476u}, // Bourbon Windsor
 {0xe438b004u,0x56b9d012u}, // Tsunami Zorrusso
 {0xc2053fd4u,0x5ddb8deau}, // Cousin Carlo's Akane
 {0x3c8e7f2cu,0xdf9cbd9eu}, // Blood Moon Bandito
 {0x9989554bu,0x6843c29cu}, // Muckspreader Bandito
 {0xa4495f21u,0xe4a66ed0u}, // Beer Buggy Bandito
 {0x7cf50a24u,0xae1f0b09u}, // DriveShaft Banshee
 {0xf0234bc1u,0x48c566adu}, // Sludge Wraith Injection
 {0x7842a043u,0x1c34e01fu}, // Tormentor Street Blazer
 {0x9c81e3fau,0x8bcd6c57u}, // Chrome Street Blazer
 {0xedd30d51u,0xc7b68315u}, // Azalea Street Blazer
 {0x2c90140au,0x328dcdd4u}, // She's All That Blista
 {0x39535da8u,0x3bb77b15u}, // Verdant Buccaneer
 {0xabd62987u,0xa5f685c8u}, // DIY Chavos
 {0xacafbd07u,0x4b60a6dbu}, // Beast Chino
 {0xa9f998edu,0x05e0fdb3u}, // Sal's Chino
 {0x9a4f9f1du,0xeac1e2fcu}, // Gentrifier Comet
 {0xc9f82edau,0x24a93b08u}, // Class Act Comet
 {0x1838fa24u,0x71fa6e48u}, // Buttermilk Comet Retro
 {0x8f2aa673u,0xbbb49691u}, // Oubliette Coquette
 {0x497abf2du,0x7626fed7u}, // Raul's Coquette Classic
 {0x73ddeceau,0xf024b91au}, // Spiderweb Coquette
 {0x2e9ce65bu,0xb5b18426u}, // Vice Vinyl Coquette
 {0x0b4c9ef4u,0x13d7a18du}, // Burning Cypher
 {0xa6d6648eu,0x9bf92bebu}, // Pop Art Cypher
 {0x624e72f5u,0xfcdd35e0u}, // Cotton Candy Devanity
 {0x786cfec2u,0x312a6ab5u}, // Born Free Deviant
 {0x814fbaffu,0xb1c9ab7cu}, // Kinetic Dominator
 {0x7a8ca3feu,0xbf21b971u}, // Anarchist Dominator
 {0x819c5979u,0x9cc2e20eu}, // Sunrise Emperor
 {0xd5b98a5eu,0x297ce0d3u}, // Big Cat Furia
 {0x275a4344u,0xb5999686u}, // Monster Futo
 {0x41b1c703u,0x0827cb1bu}, // Copperheads Gauntlet
 {0x6a198e8cu,0xf6f782c9u}, // Bullion Gauntlet
 {0x052dc6d5u,0xca351ff3u}, // Revenant Gauntlet
 {0xa6c66575u,0xd5a96ff8u}, // DriveShaft Gauntlet
 {0x8d49a72au,0xae4e9174u}, // Getaway Grouse
 {0xdb22afaeu,0xe10576e1u}, // Thirsty Grouse
 {0xf8b45269u,0xb432af1au}, // Cuban Hermes
 {0x824d80b0u,0x4a4a9eaeu}, // Red Hot Hustler
 {0x44e6bc9eu,0x2ffe9be7u}, // DriveShaft Hustler
 {0xb9e12392u,0xa57c3cc4u}, // Gold Rope Infernus
 {0x84e01b76u,0x047844dfu}, // Status RSX
 {0x2c817efbu,0x81836fd3u}, // Bloodless Jugular
 {0x79538c8bu,0x0b5a1449u}, // Cereza Manana
 {0x93064182u,0x9c63a4a4u}, // Love Buggy Outlaw
 {0xc6f67987u,0x2858d6bfu}, // Queen Bee Paragon
 {0xc9442e3cu,0x03ddeef4u}, // Party Girl Penumbra
 {0x9282e019u,0xd1c6b30cu}, // Blue Drake Penumbra
 {0x823ee454u,0x9b7157cfu}, // Blazin' Phoenix
 {0x3ad20578u,0x56e2e2f9u}, // Soaring Phoenix
 {0x37119b87u,0x7bef7717u}, // Turbo Ruiner
 {0xe4498bcbu,0xc632596du}, // Lagoon Schafter
 {0x65d9b1adu,0xb826e959u}, // DWNPLY's Schutzen
 {0xcbaf3d46u,0xbd3535d5u}, // Grady's Slamvan
 {0x23656f82u,0xe55b138eu}, // Apocalypse Stallion
 {0x0920804cu,0x389fa419u}, // Rampant Stallion
 {0x5ba17c6bu,0xc174e22cu}, // Emancipator Stallion
 {0x59f6c8adu,0x3390171fu}, // Peppermint Stanier
 {0xda173353u,0x740083fau}, // Holdout Sungrazer
 {0x44d7436au,0x144530d7u}, // Raul's Tempesta
 {0xdca211c6u,0x352265ccu}, // Mojito Tempesta
 {0xdb66b889u,0xcad4df57u}, // Axanthic Transgressor
 {0x3c5cc8f2u,0x218a42c8u}, // Martha's Vamos
 {0x1ae692a7u,0xfd3e679du}, // Donk Verus
 {0x44940bbbu,0xa442345eu}, // Lipgloss Vitello
 {0x6a996260u,0x6fd0ee70u}, // Splattered Vitello
 {0xe0270d45u,0xec526709u}, // Gold Scarab Windsor
 {0x22207623u,0x3e07a5d6u}, // GILF Windsor
 {0x8f9e80b7u,0x14b94ceau}, // Flower Child Woodland
 {0xe434343fu,0x59445280u}, // Revival Kit Car
 {0xca210aceu,0xaab63904u}, // Mountain Yosemite
 {0x902424fbu,0x65806164u}, // Glitterbomb APOC
 {0x8c6abdeeu,0x993e3cb6u}, // Pink Licorice Astron
 {0xd1c6d943u,0x0420945du}, // Pink Sunset Baller
 {0x4931c06bu,0xa8afcfc9u}, // Big Shot Baller-STD
 {0x2e00e309u,0x513ad221u}, // Gator Shack Bison
 {0x57d93f62u,0x4c1eb8ecu}, // Beach Candy Bobcat
 {0xf4d7d634u,0x1ed9ab07u}, // Flamingo Bobcat
 {0x71c45528u,0x03149f19u}, // Cherry Popper Boxville
 {0xc85ba53du,0xab9fa91fu}, // Truther Burrito
 {0xf763fecbu,0xcfa9a40du}, // Bugstars Burrito
 {0x663a8cfbu,0x2d5543acu}, // Smuggler Caracara
 {0x207f863du,0xe3517767u}, // Old Glory Caracara
 {0x45aae8bcu,0x1220ebb7u}, // Truth & Justice Caracara
 {0x21dd1cdbu,0x9330c9c3u}, // Jackals Caracara
 {0x2ae40471u,0x83320098u}, // Booty Bang Cavalcade
 {0xc33d391cu,0x148e3b60u}, // Narcos Cavalcade
 {0x1ebc3a8eu,0xd93e2ca2u}, // Nancy's Crawler
 {0xf89e6e55u,0xa450e72bu}, // Broken Oak Bobcat
 {0x8c0ac8bdu,0xfff5cf09u}, // Applesauce Bobcat
 {0xe0bb13b7u,0xec7e898fu}, // Allegiance Dorado
 {0x5d292100u,0x0d410244u}, // Fatstaks Dubsta
 {0x8427fe79u,0xbea54383u}, // Freddie's Dubsta
 {0xb3a0f4c9u,0x5772eb1fu}, // Gilded Dubsta
 {0xa071b96cu,0x58e721f3u}, // Red Queen Dubsta
 {0xbd65dc15u,0x5429b908u}, // Citrus Ganado
 {0x92aff97bu,0x09695f4eu}, // Smush! Ganado
 {0x9371e9bbu,0xdbad8e5du}, // DriveShaft Journey
 {0xd0b950d9u,0xdfad0ea9u}, // Erotic Journey
 {0xef2e4622u,0x6733de34u}, // Diamond Jubilee
 {0x72401577u,0xb80c8db9u}, // Princess Jubilee
 {0x160708b4u,0x0d86c547u}, // Black Moth Kamacho
 {0x59752805u,0x9a7e96f5u}, // Gunrunner Kamacho
 {0x0842d13au,0x5fafaf2fu}, // Venomous Marshall
 {0xf7937915u,0x9b5807e5u}, // DriveShaft Marshall
 {0xc7056066u,0x38987adcu}, // Beer Monster Marshall
 {0x6e4a93c1u,0xc9c8417du}, // Preacher's Moocher
 {0x51b12e9au,0x3d0ae4d0u}, // Battler Picador
 {0x89c2b97bu,0xb769cbe3u}, // Seafoam Picador
 {0xc8506214u,0x5795aecdu}, // Caliente Picador
 {0x470e2a35u,0x06ec0aecu}, // Trippin' Picador
 {0xc7fd956du,0xfd180fc3u}, // Mud Crasher Rancher
 {0xe2960a27u,0x9406b65du}, // Red Apple Orchard Rancher
 {0x7938755au,0x83122241u}, // Flower Powered Rancher
 {0x36c320d2u,0xbb27f000u}, // Cheshire Rebel
 {0xded9470eu,0xf916eb7du}, // Trash Rebel
 {0x4554abc3u,0xecb1223fu}, // Bret's Rebel
 {0xfc5ef0b0u,0xe477c482u}, // Busted Cheater Rebel
 {0xa110408fu,0x7b2b0a02u}, // Finns Reclaimer
 {0xb2a1a072u,0x0459c52du}, // Survivor Riata
 {0x98ca3457u,0xe4071965u}, // AudaCity Sandking
 {0x0bc3898bu,0x57a00fa1u}, // Cultivator Sandking
 {0x73f36d1cu,0x1e64b305u}, // Shrimp and Save Shifter
 {0xee03d49au,0x842a9a8fu}, // Charred Toros
 {0x0dc0757eu,0x5016bd80u}, // Lustrous Toros
 {0x92caa156u,0x77b61b90u}, // Gravekeeper Walton
 {0xaee84d5eu,0x235764f0u}, // Blue Silk Walton
 {0xd6fbdb9du,0x4b445e4cu}, // Fruit Outlet Walton
 {0xa075f4edu,0x4acfe1dfu}, // Tap-Tap Walton
 {0x7916be9fu,0x4027cd57u}, // Beer Nuts Yosemite
 {0x6cd98932u,0x481945fbu}, // Interdimensional Youga
 {0x571508a7u,0xfdd4b4adu}, // King of Swing Youga
 {0x510bfa2au,0x0cddb44cu}, // Third Eye Youga
 {0xb6a302b8u,0xf388c1d5u}, // Love Fist Youga
 {0xf71d3444u,0x178f37a4u}, // DriveShaft Youga
 {0xa5ef8da9u,0xefbcec69u}, // Circles of Hell Youga
 {0xed9cb45cu,0xb65c2846u}, // Elven Queen Youga
 {0xe1d9d7c3u,0x22fba983u}, // Acid Youga
 {0x83decb75u,0x20d6702fu}, // Tropic Dawn Youga
 {0x12ca79f2u,0xee805833u}, // Burnished Alvino
 {0x8dcd9f52u,0x2e8939abu}, // Monarch Avarus
 {0x20533f9cu,0x5db2284cu}, // Final Chapter Avarus
 {0x3ac95dfdu,0x0aa70462u}, // Hellraiser Avarus
 {0xbad8854eu,0xb0a71748u}, // Midnight Sun Avarus
 {0x3acef0e3u,0x62d89a6au}, // Smokescreen Carbon RS
 {0x5b8c586du,0x20eebb17u}, // Hung Carbon RS
 {0xf82c2cfdu,0xe6347ed2u}, // Magma Cliffhanger
 {0x6f9c46f0u,0x1ce31f57u}, // Sandblasted Cliffhanger
 {0x02811addu,0xef1d450au}, // Crushed Velvet Double-T
 {0xc14a3c71u,0x098bd363u}, // Flipside Enduro
 {0xf90ff492u,0xa5aaf75fu}, // Thicc Esskey
 {0x9a64fbfbu,0x1bd38367u}, // Dogfight FCR
 {0x11922c5fu,0xf3bac7c7u}, // Booty FCR 1000
 {0xa6a3a5dau,0xd9510b52u}, // Emilio's Lectro
 {0xa76af6b8u,0x9556b575u}, // Pacific Manchez
 {0x98c095d7u,0xb431823bu}, // MyWays Manchez
 {0xdd291b6cu,0x2ca6bdbbu}, // Tropical Manchez
 {0xa04bc877u,0x6b59623fu}, // Cultist Nightblade
 {0xd2e1baa0u,0xcd340ca1u}, // Highwayman Sanchez
 {0xe4814153u,0x134c1165u}, // Memorial Sanchez
 {0x147b9c1eu,0x5b88a42cu}, // Pharaoh Sanchez
 {0xaae3b000u,0x4adb02d1u}, // Royal Sanchez
 {0x0cced823u,0x04364df2u}, // Sunset Sanchez
 {0x144384bfu,0xb5c00ec0u}, // Berserker Sanchez
 {0x34c2afddu,0x99a7c190u}, // AudaCity Sanchez
 {0x46209133u,0xdd3ad68cu}, // Jackals Sanchez
 {0x852bd335u,0xc3a10d19u}, // KD's SFB 1000
 {0xa3704e63u,0xa00ef733u}, // Blood Fever Sovereign
 {0x1f38eeb4u,0x927d9791u}, // Obsidian Sovereign
 {0x73ad52f6u,0xb0d6247eu}, // Peacock Sovereign
 {0x60cc8c9fu,0x2aad89eau}, // DriveShaft Sovereign
 {0x8571eac9u,0x540aa6fdu}, // Oxygen Zombie Bobber
 {0xddf2feaau,0xb6a86885u}, // Dirt Rocket Zombie Bobber
 {0x1356d080u,0x6f691726u}, // Emerald Zombie Bobber
 {0x7822aef6u,0xd4cb11eau}, // Searing Zombie Bobber
 {0xc417912eu,0xcb96b655u}, // Malibu Zombie Bobber
 {0x00000000u,0x9cf77514u}, // Snapmatic Penumbra FF
 {0x00000000u,0xb2761afau}, // Apollo Aggregates Rumpo
 {0x00000000u,0x7d48eaeeu}, // CLB Promo Cheetah
 {0x00000000u,0x25520c8fu}, // Dre'Quan's Widebody Dubsta
 {0x503deed3u,0x8ef66517u}, // '67 Dominator Buggy
 {0x95497580u,0xcbdec502u}, // Elegy Venturas BLVD
};
