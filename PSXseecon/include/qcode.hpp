#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace nwk {
	enum class Qcode : uint32_t {
		Qs0 = 0U, Qs1, Qs2, Qs3, Qs4, Qs5, Qs6, Qs7, Qs8, Qs9,
		Qs10, Qs11, Qs12, Qs13, Qs14, Qs15, Qs16, Qs17, Qs18, Qs19,
		Qs20, Qs21, Qs22, Qs23, Qs24, Qs25, Qs26, Qs27, Qs28, Qs29,
		Qs30, Qs31, Qs32, Qs33, Qs34, Qs35, Qs36, Qs37, Qs38, Qs39,
		Qs40, Qs41, Qs42, Qs43, Qs44, Qs45, Qs46, Qs47, Qs48, Qs49,
		Qs50, Qs51, Qs52, Qs53, Qs54, Qs55, Qs56, Qs57, Qs58, Qs59,
		Qs60, Qs61, Qs62, Qs63, Qs64, Qs65, Qs66, Qs67, Qs68, Qs69,
		Qs70, Qs71, Qs72, Qs73, Qs74, Qs75, Qs76, Qs77, Qs78, Qs79,
		Qs80, Qs81, Qs82, Qs83, Qs84, Qs85, Qs86, Qs87, Qs88, Qs89,
		Qs90, Qs91, Qs92, Qs93, Qs94, Qs95, Qs96, Qs97, Qs98, Qs99,
		Qs100, Qs101, Qs102, Qs103, Qs104, Qs105, Qs106, Qs107, Qs108, Qs109,
		Qs110, Qs111, Qs112, Qs113, Qs114, Qs115, Qs116, Qs117, Qs118, Qs119,
		Qs120, Qs121, Qs122, Qs123, Qs124, Qs125, Qs126, Qs127, Qs128, Qs129,
		Qs130, Qs131, Qs132, Qs133, Qs134, Qs135, Qs136, Qs137, Qs138, Qs139,
		Qs140, Qs141, Qs142, Qs143, Qs144, Qs145, Qs146, Qs147, Qs148, Qs149,
		Qs150, Qs151, Qs152, Qs153, Qs154, Qs155, Qs156, Qs157, Qs158, Qs159,
		Qs160, Qs161, Qs162, Qs163, Qs164, Qs165, Qs166, Qs167, Qs168, Qs169,
		Qs170, Qs171, Qs172, Qs173, Qs174, Qs175, Qs176, Qs177, Qs178, Qs179,
		Qs180, Qs181, Qs182, Qs183, Qs184, Qs185, Qs186, Qs187, Qs188, Qs189,
		Qs190, Qs191, Qs192, Qs193, Qs194, Qs195, Qs196, Qs197, Qs198, Qs199,
		Qs200, Qs201, Qs202, Qs203, Qs204, Qs205, Qs206, Qs207, Qs208, Qs209,
		Qs210, Qs211, Qs212, Qs213, Qs214, Qs215, Qs216, Qs217, Qs218, Qs219,
		Qs220, Qs221, Qs222, Qs223, Qs224, Qs225, Qs226, Qs227, Qs228, Qs229,
		Qs230, Qs231, Qs232, Qs233, Qs234, Qs235, Qs236, Qs237, Qs238, Qs239,
		Qs240, Qs241, Qs242, Qs243, Qs244, Qs245, Qs246, Qs247, Qs248, Qs249,
		Qs250, Qs251, Qs252, Qs253, Qs254, Qs255, Qs256, Qs257, Qs258, Qs259,
		Qs260, Qs261, Qs262, Qs263, Qs264, Qs265, Qs266, Qs267, Qs268, Qs269,
		Qs270, Qs271, Qs272, Qs273, Qs274, Qs275, Qs276, Qs277, Qs278, Qs279,
		Qs280, Qs281, Qs282, Qs283, Qs284, Qs285, Qs286, Qs287, Qs288, Qs289,
		Qs290, Qs291, Qs292, Qs293, Qs294, Qs295, Qs296, Qs297, Qs298, Qs299,
		Qs300, Qs301, Qs302, Qs303, Qs304, Qs305, Qs306, Qs307, Qs308, Qs309,
		Qs310, Qs311, Qs312, Qs313, Qs314, Qs315, Qs316, Qs317, Qs318, Qs319,
		Qs320, Qs321, Qs322, Qs323, Qs324, Qs325, Qs326, Qs327, Qs328, Qs329,
		Qs330, Qs331, Qs332, Qs333, Qs334, Qs335, Qs336, Qs337, Qs338, Qs339,
		Qs340, Qs341, Qs342, Qs343, Qs344, Qs345, Qs346, Qs347, Qs348, Qs349,
		Qs350, Qs351, Qs352, Qs353, Qs354, Qs355, Qs356, Qs357, Qs358, Qs359,
		Qs360, Qs361, Qs362, Qs363, Qs364, Qs365, Qs366, Qs367, Qs368, Qs369,
		Qs370, Qs371, Qs372, Qs373, Qs374, Qs375, Qs376, Qs377, Qs378, Qs379,
		Qs380, Qs381, Qs382, Qs383, Qs384, Qs385, Qs386, Qs387, Qs388, Qs389,
		Qs390, Qs391, Qs392, Qs393, Qs394, Qs395, Qs396, Qs397, Qs398, Qs399,
		Qs400, Qs401, Qs402, Qs403, Qs404, Qs405, Qs406, Qs407, Qs408, Qs409,
		Qs410, Qs411, Qs412, Qs413, Qs414, Qs415, Qs416, Qs417, Qs418, Qs419,
		Qs420, Qs421, Qs422, Qs423, Qs424, Qs425, Qs426, Qs427, Qs428, Qs429,
		Qs430, Qs431, Qs432, Qs433, Qs434, Qs435, Qs436, Qs437, Qs438, Qs439,
		Qs440, Qs441, Qs442, Qs443, Qs444, Qs445, Qs446, Qs447, Qs448, Qs449,
		Qs450, Qs451, Qs452, Qs453, Qs454, Qs455, Qs456, Qs457, Qs458, Qs459,
		Qs460, Qs461, Qs462, Qs463, Qs464, Qs465, Qs466, Qs467, Qs468, Qs469,
		Qs470, Qs471, Qs472, Qs473, Qs474, Qs475, Qs476, Qs477, Qs478, Qs479,
		Qs480, Qs481, Qs482, Qs483, Qs484, Qs485, Qs486, Qs487, Qs488, Qs489,
		Qs490, Qs491, Qs492, Qs493, Qs494, Qs495, Qs496, Qs497, Qs498, Qs499,
		Qs500, Qs501, Qs502, Qs503, Qs504, Qs505, Qs506, Qs507, Qs508, Qs509,
		Qs510, Qs511, Qs512, Qs513, Qs514, Qs515, Qs516, Qs517, Qs518, Qs519,
		Qs520, Qs521, Qs522, Qs523, Qs524, Qs525, Qs526, Qs527, Qs528, Qs529,
		Qs530, Qs531, Qs532, Qs533, Qs534, Qs535, Qs536, Qs537, Qs538, Qs539,
		Qs540, Qs541, Qs542, Qs543, Qs544, Qs545, Qs546, Qs547, Qs548, Qs549,
		Qs550, Qs551, Qs552, Qs553, Qs554, Qs555, Qs556, Qs557, Qs558, Qs559,
		Qs560, Qs561, QsSIZE,

		Qh0 = 1'000U, Qh1, Qh2, Qh3, Qh4, Qh5, Qh6, Qh7, Qh8, Qh9,
		Qh10, Qh11, Qh12, Qh13, Qh14, Qh15, Qh16, Qh17, Qh18, Qh19,
		Qh20, Qh21, Qh22, Qh23, Qh24, Qh25, Qh26, Qh27, Qh28, Qh29,
		Qh30, Qh31, Qh32, Qh33, Qh34, Qh35, Qh36, Qh37, Qh38, Qh39,
		Qh40, Qh41, Qh42, Qh43, Qh44, Qh45, Qh46, Qh47, Qh48, Qh49,
		Qh50, Qh51, Qh52, Qh53, Qh54, Qh55, Qh56, Qh57, Qh58, Qh59,
		Qh60, Qh61, Qh62, Qh63, Qh64, Qh65, Qh66, Qh67, Qh68, Qh69,
		Qh70, Qh71, Qh72, Qh73, Qh74, Qh75, Qh76, Qh77, Qh78, Qh79,
		Qh80, Qh81, Qh82, Qh83, Qh84, Qh85, Qh86, Qh87, Qh88, Qh89,
		Qh90, Qh91, Qh92, Qh93, Qh94, Qh95, Qh96, Qh97, Qh98, Qh99,
		Qh100, Qh101, Qh102, Qh103, Qh104, Qh105, Qh106, Qh107, Qh108, Qh109,
		Qh110, Qh111, Qh112, Qh113, Qh114, Qh115, Qh116, Qh117, Qh118, Qh119,
		Qh120, Qh121, Qh122, Qh123, Qh124, Qh125, Qh126, Qh127, Qh128, Qh129,
		Qh130, Qh131, Qh132, Qh133, Qh134, Qh135, Qh136, Qh137, Qh138, Qh139,
		Qh140, Qh141, Qh142, Qh143, Qh144, Qh145, Qh146, Qh147, Qh148, Qh149,
		Qh150, Qh151, Qh152, Qh153, Qh154, Qh155, Qh156, Qh157, Qh158, Qh159,
		Qh160, Qh161, Qh162, Qh163, Qh164, Qh165, Qh166, Qh167, Qh168, Qh169,
		Qh170, Qh171, Qh172, Qh173, Qh174, Qh175, Qh176, Qh177, Qh178, Qh179,
		Qh180, Qh181, Qh182, Qh183, Qh184, Qh185, Qh186, Qh187, Qh188, Qh189,
		Qh190, Qh191, Qh192, Qh193, Qh194, Qh195, Qh196, Qh197, Qh198, Qh199,
		Qh200, Qh201, Qh202, Qh203, Qh204, Qh205, Qh206, Qh207, Qh208, Qh209,
		Qh210, Qh211, Qh212, Qh213, Qh214, Qh215, Qh216, Qh217, Qh218, Qh219,
		Qh220, Qh221, Qh222, Qh223, Qh224, Qh225, Qh226, Qh227, Qh228, Qh229,
		Qh230, Qh231, Qh232, Qh233, Qh234, Qh235, Qh236, Qh237, Qh238, Qh239,
		Qh240, Qh241, Qh242, Qh243, Qh244, Qh245, Qh246, Qh247, Qh248, Qh249,
		Qh250, Qh251, Qh252, Qh253, Qh254, Qh255, Qh256, Qh257, Qh258, Qh259,
		Qh260, Qh261, Qh262, Qh263, Qh264, Qh265, Qh266, Qh267, Qh268, Qh269,
		Qh270, Qh271, Qh272, Qh273, Qh274, Qh275, Qh276, Qh277, Qh278, Qh279,
		Qh280, Qh281, Qh282, Qh283, Qh284, Qh285, Qh286, Qh287, Qh288, Qh289,
		Qh290, Qh291, Qh292, Qh293, Qh294, Qh295, Qh296, Qh297, Qh298, Qh299,
		Qh300, Qh301, Qh302, Qh303, Qh304, Qh305, Qh306, Qh307, Qh308, Qh309,
		Qh310, Qh311, Qh312, Qh313, Qh314, Qh315, Qh316, Qh317, Qh318, Qh319,
		Qh320, Qh321, Qh322, Qh323, Qh324, Qh325, Qh326, Qh327, Qh328, Qh329,
		Qh330, Qh331, Qh332, Qh333, Qh334, Qh335, Qh336, Qh337, Qh338, Qh339,
		Qh340, Qh341, Qh342, Qh343, Qh344, Qh345, Qh346, Qh347, Qh348, Qh349,
		Qh350, Qh351, Qh352, Qh353, Qh354, Qh355, Qh356, Qh357, Qh358, Qh359,
		Qh360, Qh361, Qh362, Qh363, Qh364, Qh365, Qh366, Qh367, Qh368, Qh369,
		Qh370, Qh371, Qh372, Qh373, Qh374, Qh375, Qh376, Qh377, Qh378, Qh379,
		Qh380, Qh381, Qh382, Qh383, Qh384, Qh385, Qh386, Qh387, Qh388, Qh389,
		Qh390, Qh391, Qh392, Qh393, Qh394, Qh395, Qh396, Qh397, Qh398, Qh399,
		Qh400, Qh401, Qh402, Qh403, Qh404, Qh405, Qh406, Qh407, Qh408, Qh409,
		Qh410, Qh411, Qh412, Qh413, Qh414, Qh415, Qh416, Qh417, Qh418, Qh419,
		Qh420, Qh421, Qh422, Qh423, Qh424, Qh425, Qh426, Qh427, Qh428, Qh429,
		Qh430, QhSIZE,
		Qh998 = 1998U,    // special control variable from PSXseecon, not from PSX

		Qi0 = 2'000U, Qi1, Qi2, Qi3, Qi4, Qi5, Qi6, Qi7, Qi8, Qi9,
		Qi10, Qi11, Qi12, Qi13, Qi14, Qi15, Qi16, Qi17, Qi18, Qi19,
		Qi20, Qi21, Qi22, Qi23, Qi24, Qi25, Qi26, Qi27, Qi28, Qi29,
		Qi30, Qi31, Qi32, Qi33, Qi34, Qi35, Qi36, Qi37, Qi38, Qi39,
		Qi40, Qi41, Qi42, Qi43, Qi44, Qi45, Qi46, Qi47, Qi48, Qi49,
		Qi50, Qi51, Qi52, Qi53, Qi54, Qi55, Qi56, Qi57, Qi58, Qi59,
		Qi60, Qi61, Qi62, Qi63, Qi64, Qi65, Qi66, Qi67, Qi68, Qi69,
		Qi70, Qi71, Qi72, Qi73, Qi74, Qi75, Qi76, Qi77, Qi78, Qi79,
		Qi80, Qi81, Qi82, Qi83, Qi84, Qi85, Qi86, Qi87, Qi88, Qi89,
		Qi90, Qi91, Qi92, Qi93, Qi94, Qi95, Qi96, Qi97, Qi98, Qi99,
		Qi100, Qi101, Qi102, Qi103, Qi104, Qi105, Qi106, Qi107, Qi108, Qi109,
		Qi110, Qi111, Qi112, Qi113, Qi114, Qi115, Qi116, Qi117, Qi118, Qi119,
		Qi120, Qi121, Qi122, Qi123, Qi124, Qi125, Qi126, Qi127, Qi128, Qi129,
		Qi130, Qi131, Qi132, Qi133, Qi134, Qi135, Qi136, Qi137, Qi138, Qi139,
		Qi140, Qi141, Qi142, Qi143, Qi144, Qi145, Qi146, Qi147, Qi148, Qi149,
		Qi150, Qi151, Qi152, Qi153, Qi154, Qi155, Qi156, Qi157, Qi158, Qi159,
		Qi160, Qi161, Qi162, Qi163, Qi164, Qi165, Qi166, Qi167, Qi168, Qi169,
		Qi170, Qi171, Qi172, Qi173, Qi174, Qi175, Qi176, Qi177, Qi178, Qi179,
		Qi180, Qi181, Qi182, Qi183, Qi184, Qi185, Qi186, Qi187, Qi188, Qi189,
		Qi190, Qi191, Qi192, Qi193, Qi194, Qi195, Qi196, Qi197, Qi198, Qi199,
		Qi200, Qi201, Qi202, Qi203, Qi204, Qi205, Qi206, Qi207, Qi208, Qi209,
		Qi210, Qi211, Qi212, Qi213, Qi214, Qi215, Qi216, Qi217, Qi218, Qi219,
		Qi220, Qi221, Qi222, Qi223, Qi224, Qi225, Qi226, Qi227, Qi228, Qi229,
		Qi230, Qi231, Qi232, Qi233, Qi234, Qi235, Qi236, Qi237, Qi238, Qi239,
		Qi240, Qi241, Qi242, Qi243, Qi244, Qi245, Qi246, Qi247, Qi248, Qi249,
		Qi250, Qi251, Qi252, Qi253, Qi254, Qi255, Qi256, Qi257, Qi258, Qi259,
		Qi260, Qi261, Qi262, Qi263, Qi264, Qi265, Qi266, Qi267, Qi268, Qi269,
		Qi270, Qi271, Qi272, Qi273, Qi274, QiSIZE,

		//   = static_cast<uint32_t>(Qcode::Qexpanded)
		Qexpanded = 3'000U,
		FreqsAntennaVHF_L = 3'006U, FreqsAntennaVHF_C, FreqsAntennaVHF_R, FreqsAntennaHF_L, FreqsAntennaHF_R,
		TcasPanOff, TcasPanOn, TcasPanL, TcasPanR, TcasPanAb, TcasPanNo, TcasPanBe, TcasPanStby, TcasPanXpdr, TcasPanTA, TcasPanRATA,
		RcpLa, RcpLs, RcpCa, RcpCs, RcpRa, RcpRs, SquawkDispl,
		EcpNdModeCp = 3032U, EcpNdRangeCp,
		EcpNdModeFo = 3053U, EcpNdRangeFo, XpdrFail,

		McpPshThr = 3063U, McpPshSpd, McpPshLnv, McpPshVnv, McpPshFlc, McpPshHdgHld, McpPshVs, McpPshAltHld, McpPshLoc, McpPshApp, McpPshCmdL, McpPshCmdC, McpPshCmdR,

		MastWarnCp = 3114U, MastWarnFo,
		TimeClockL = 3124U, TimeClockR, ElapMinsL, ElapMinsR, ChroSecsL, ChroSecsR, TimeClockL2, TimeClockL3,
		AltnFlaps = 3133U, TimeClockR2, TimeClockR3,
		AltnFlap = 3162U, AltnGearNsBd, AltnGearWing, GsInhb, FlapOvrd, GearOvrd, TerrOvrd,
		HydEng1 = 3188U, HydEng2, HydEng3, HydEng4,
		UtilL = 3194U, UtilR, Battery, ApuGen1, ApuGen2, ExtPow1, ExtPow2, BusTie1, BusTie2, BusTie3, BusTie4, GenCont1, GenCont2, GenCont3, GenCont4, DriveDisc1, DriveDisc2,
		DriveDisc3, DriveDisc4,
		Eec1 = 3216U, Eec2, Eec3, Eec4,
		Elt = 3224U, NaiPush1, NaiPush2, NaiPush3, NaiPush4,
		WaiPush = 3233U,
		WdoHeatL = 3239U, WdoHeatR, FuelXfeed1, FuelXfeed2, FuelXfeed3, FuelXfeed4, FuelMain1Fwd, FuelMain1Aft, FuelOvrd2Fwd, FuelOvrd2Aft, FuelMain2Fwd, FuelMain2Aft,
		FuelMain3Fwd, FuelMain3Aft, FuelOvrd3Fwd, FuelOvrd3Aft, FuelMain4Fwd, FuelMain4Aft, FuelAuxL, FuelAuxR, FuelCtrL, FuelCtrR, FuelStabL, FuelStabR,
		IgnitCon = 3264U,
		AutoStart = 3266U, EngStartSw1, EngStartSw2, EngStartSw3, EngStartSw4,
		JettNozzL = 3271U, JettNozzR,
		FireEng1 = 3275U, FireEng2, FireEng3, FireEng4, FireApu,
		FireArmFwd = 3280U, FireArmAft, FireArmMain, FireCargoDisch,
		FuelXfer = 3291U,
		YawDamperUpr = 3294U, YawDamperLwr,
		OutflowManL = 3298U, OutflowManR,
		FltDeckFan = 3309U,
		ZoneReset = 3310U, TrimAir, RecircUpr, RecircLwr, HighFlow, PackReset, Gasper, Humid, AftCargoHeat,
		IslnValveL = 3323U, IslnValveR, ApuValve, EngBleed1, EngBleed2, EngBleed3, EngBleed4,
		SquibEng1 = 3365U, SquibEng2, SquibEng3, SquibEng4, SquibApu, SquibA, SquibB, SquibC, SquibD, SquibE, SquibF, SquibAH, SquibBJ, SquibCK, SquibDL, SquibEM, SquibFN, SquibGP,
		FuelCutoff1 = 3392U, FuelCutoff2, FuelCutoff3, FuelCutoff4,
		KeybCduL = 3401U, KeybCduC, KeybCduR,
		RudderCtr = 3417U,
		EvacLight = 3424U,
		BldAirDuctL = 3428, BldAirDuctC, BldAirDuctR,
    ATActive = 3434U, BigSmallFreqSwitchL, BigSmallFreqSwitchC, BigSmallFreqSwitchR,
		// xpndr
		XpndrPshButton_0 = 3480U, XpndrPshButton_1, XpndrPshButton_2, XpndrPshButton_3, XpndrPshButton_4, XpndrPshButton_5,
		XpndrPshButton_6, XpndrPshButton_7, XpndrPshButton_CLR, XpndrPshButton_IDNT, XpndrPshButton_TEST, XpndrPshButton_FL,
		// Wipers
		WiperL0, WiperL1, WiperL2, WiperL3, WiperR0, WiperR1, WiperR2, WiperR3,
		// Acp buttons
		AcpPshButton_0L = 3500U, AcpPshButton_1L, AcpPshButton_2L, AcpPshButton_3L, AcpPshButton_4L, AcpPshButton_5L, AcpPshButton_6L, AcpPshButton_7L,
		AcpPshButton_8L, AcpPshButton_9L, AcpPshButton_10L, AcpPshButton_11L, AcpPshButton_12L, AcpPshButton_13L, AcpPshButton_14L, AcpPshButton_15L,
		AcpPshButton_16L, AcpPshButton_17L, AcpPshButton_18L, AcpPshButton_19L, AcpPshButton_20L, AcpPshButton_21L, AcpPshButton_22L, AcpPshButton_23L,
		AcpPshButton_24L, AcpPshButton_25L, AcpPshButton_26L, AcpPshButton_27L,
		AcpPshButton_0C = 3530U, AcpPshButton_1C, AcpPshButton_2C, AcpPshButton_3C, AcpPshButton_4C, AcpPshButton_5C, AcpPshButton_6C, AcpPshButton_7C,
		AcpPshButton_8C, AcpPshButton_9C, AcpPshButton_10C, AcpPshButton_11C, AcpPshButton_12C, AcpPshButton_13C, AcpPshButton_14C, AcpPshButton_15C,
		AcpPshButton_16C, AcpPshButton_17C, AcpPshButton_18C, AcpPshButton_19C, AcpPshButton_20C, AcpPshButton_21C, AcpPshButton_22C, AcpPshButton_23C,
		AcpPshButton_24C, AcpPshButton_25C, AcpPshButton_26C, AcpPshButton_27C,
		AcpPshButton_0R = 3560U, AcpPshButton_1R, AcpPshButton_2R, AcpPshButton_3R, AcpPshButton_4R, AcpPshButton_5R, AcpPshButton_6R, AcpPshButton_7R,
		AcpPshButton_8R, AcpPshButton_9R, AcpPshButton_10R, AcpPshButton_11R, AcpPshButton_12R, AcpPshButton_13R, AcpPshButton_14R, AcpPshButton_15R,
		AcpPshButton_16R, AcpPshButton_17R, AcpPshButton_18R, AcpPshButton_19R, AcpPshButton_20R, AcpPshButton_21R, AcpPshButton_22R, AcpPshButton_23R,
		AcpPshButton_24R, AcpPshButton_25R, AcpPshButton_26R, AcpPshButton_27R,
		// Rcp
		RcpPshButton_0L = 3600U, RcpPshButton_1L, RcpPshButton_2L, RcpPshButton_3L, RcpPshButton_4L, RcpPshButton_5L, RcpPshButton_6L, RcpPshButton_7L,
		RcpPshButton_0C = 3610U, RcpPshButton_1C, RcpPshButton_2C, RcpPshButton_3C, RcpPshButton_4C, RcpPshButton_5C, RcpPshButton_6C, RcpPshButton_7C,
		RcpPshButton_0R = 3620U, RcpPshButton_1R, RcpPshButton_2R, RcpPshButton_3R, RcpPshButton_4R, RcpPshButton_5R, RcpPshButton_6R, RcpPshButton_7R,
		EvacHornPush, EvacTestPress,
		// ACP rotary selectors
		AcpRotSelVHF_L_L = 3630U, AcpRotSelVHF_C_L, AcpRotSelVHF_R_L, AcpRotSelFLT_L, AcpRotSelCAB_L, AcpRotSelPA_L, AcpRotSelHF_L_L,
		AcpRotSelHF_R_L, AcpRotSelSAT_L_L, AcpRotSelSAT_R_L, AcpRotSelSPKR_L, AcpRotSelVolVA_L, AcpRotSelVolAPP_L, AcpRotSelVORADF_L, AcpRotVBR_L, AcpRotIM_L,
		AcpRotSelVHF_L_C = 3650U, AcpRotSelVHF_C_C, AcpRotSelVHF_R_C, AcpRotSelFLT_C, AcpRotSelCAB_C, AcpRotSelPA_C, AcpRotSelHF_L_C,
		AcpRotSelHF_R_C, AcpRotSelSAT_L_C, AcpRotSelSAT_R_C, AcpRotSelSPKR_C, AcpRotSelVolVA_C, AcpRotSelVolAPP_C, AcpRotSelVORADF_C, AcpRotVBR_C, AcpRotIM_C,
		AcpRotSelVHF_L_R = 3670U, AcpRotSelVHF_C_R, AcpRotSelVHF_R_R, AcpRotSelFLT_R, AcpRotSelCAB_R, AcpRotSelPA_R, AcpRotSelHF_L_R,
		AcpRotSelHF_R_R, AcpRotSelSAT_L_R, AcpRotSelSAT_R_R, AcpRotSelSPKR_R, AcpRotSelVolVA_R, AcpRotSelVolAPP_R, AcpRotSelVORADF_R, AcpRotVBR_R, AcpRotIM_R,
		EmerLtL, EmerLtR, EvacArmL, EvacArmR,
		// 
		HFSensL = 3690U, BigFreqKnobL, SmallFreqKnobL, HFSensC, BigFreqKnobC, SmallFreqKnobC, HFSensR, BigFreqKnobR, SmallFreqKnobR,
		// Thrust Levers
		Tla1 = 3700U, Tla2, Tla3, Tla4, ThrustDiscLeft, ThrustDiscRight, ThrustTOGALeft, ThrustTOGARight, ElevatorStick, AileronControlW, RudderPedals, ToeBrakeLeft, ToeBrakeRight,
		// Acp CallFr Lights
		CallFrVhfL_L = 3720U, CallFrVhfC_L, CallFrVhfR_L, CallFrIntph_L, CallFrCabin_L, CallFrHfL_L, CallFrHfR_L,
		CallFrVhfL_C, CallFrVhfC_C, CallFrVhfR_C, CallFrIntph_C, CallFrCabin_C, CallFrHfL_C, CallFrHfR_C,
		CallFrVhfL_R, CallFrVhfC_R, CallFrVhfR_R, CallFrIntph_R, CallFrCabin_R, CallFrHfL_R, CallFrHfR_R,
		// OnOfOn terminal vars
		NaiTogg1OnL, NaiTogg1OnR, NaiTogg2OnL, NaiTogg2OnR, NaiTogg3OnL, NaiTogg3OnR, NaiTogg4OnL, NaiTogg4OnR, WaiToggOnL, WaiToggOnR,
		LtIndTestOnL, LtIndTestOnR, LtBeaconOnL, LtBeaconOnR, OutflowToggOnL, OutflowToggOnR,
		EcpAdfLCpOnL, EcpAdfLCpOnR, EcpAdfRCpOnL, EcpAdfRCpOnR, EcpAdfLFoOnL, EcpAdfLFoOnR, EcpAdfRFoOnL, EcpAdfRFoOnR,
		StabTrimCpOnL, StabTrimCpOnR, StabTrimCFoOnL, StabTrimFoOnR, ObsAudioL, ObsAudioR, GearLeverUp, GearLeverOff, GearLeverDn,
		StabTrimCut2On, StabTrimCut2Off, StabTrimCut3On, StabTrimCut3Off, EltL, EltR,

		// rotary switches terminals
		NoSmokingOff = 3780U, NoSmokingAuto, NoSmokingOn, SeatbeltsOff, SeatbeltsAuto, SeatbeltsOn, StbyPowerOff, StbyPowerAuto, StbyPowerBat,
		PackSel1Off, PackSel1Norm, PackSel1A, PackSel1B, PackSel2Off, PackSel2Norm, PackSel2A, PackSel2B, PackSel3Off, PackSel3Norm, PackSel3A, PackSel3B,
		IrsLOff = 3804U, IrsLAlign, IrsLNav, IrsLAtt, IrsCOff, IrsCAlign, IrsCNav, IrsCAtt, IrsROff, IrsRAlign, IrsRNav, IrsRAtt,
		ApuStartOff, ApuStartOn, ApuStartStart,

    BigSmallFreqKnobL = 3819U, BigSmallFreqKnobC, BigSmallFreqKnobR,

		IndbCrtCpEicas = 3822U, IndbCrtCpNorm, IndbCrtCpPfd, LwrCrtCpIcasPri, LwrCrtCpNorm, LwrCrtCpNd,
		IndbCrtFoPfd, IndbCrtFoNorm, IndbCrtFoEicas, LwrCrtFoNd, LwrCrtFoNorm, LwrCrtFoIcasPri,
		SrceFltDirCpL, SrceFltDirCpC, SrceFltDirCpR,
		SrceNavCpFL, SrceNavCpFR, SrceNavCpCL, SrceNavCpCC,
		SrceEiuCpL, SrceEiuCpA, SrceEiuCpC, SrceEiuCpR,
		SrceIrsCp0, SrceIrsCp1, SrceIrsCp2, SrceIrsCp3,
		SrceAdcCp0, SrceAdcCp1, SrceAdcCp2, SrceAdcCp3,
		SrceFltDirFoL, SrceFltDirFoC, SrceFltDirFoR,
		SrceNavFoCC, SrceNavFoCR, SrceNavFoFL, SrceNavFoFR,
		SrceEiuFoL, SrceEiuFoC, SrceEiuFoA, SrceEiuFoR,
		SrceIrsFo0, SrceIrsFo1, SrceIrsFo2, SrceIrsFo3,
		SrceAdcFo0, SrceAdcFo1, SrceAdcFo2, SrceAdcFo3,
		IgnitSelStby1, IgnitSelStbyN, IgnitSelStby2, IgnitSelAuto0, IgnitSelAut1, IgnitSelAuto2, IgnitSelAut3,
		HydDem10, HydDem11, HydDem12, HydDem13,
		HydDem2Off, HydDem2Auto, HydDem2On,
		HydDem3Off, HydDem3Auto, HydDem3On,
		HydDem4Aux, HydDem4_1, HydDem4Auto, HydDem4On,
		AltnFlapsRet, AltnFlapsOff, AltnFlapsExt, EquipCoolingS, EquipCoolingN, EquipCoolingO, EiuEicasL, EiuEicasA, EiuEicasC, EiuEicasR,
		EcpNdModeCpAp, EcpNdModeCpVo, EcpNdModeCpMa, EcpNdModeCpPL,
		EcpNdRangeCp5, EcpNdRangeCp10, EcpNdRangeCp20, EcpNdRangeCp40, EcpNdRangeCp80, EcpNdRangeCp160, EcpNdRangeCp320, EcpNdRangeCp640,
		EcpNdModeFoAp, EcpNdModeFoVo, EcpNdModeFoMa, EcpNdModeFoPL,
		EcpNdRangeFo5, EcpNdRangeFo10, EcpNdRangeFo20, EcpNdRangeFo40, EcpNdRangeFo80, EcpNdRangeFo160, EcpNdRangeFo320, EcpNdRangeFo640,
		AutobrRTO, AutobrOFF, AutobrDISARM, Autobr1, Autobr2, Autobr3, Autobr4, AutobrMAXAUTO,
		CabAltContSelN, CabAltContSelA, CabAltContSelB, StbyIlsSw0, StbyIlsSw1, StbyIlsSw2,
		FireEng1Pulled, FireEng1Override, FireEng1M22, FireEng1M15, FireEng1P15, FireEng1P22,
		FireEng2Pulled, FireEng2Override, FireEng2M22, FireEng2M15, FireEng2P15, FireEng2P22,
		FireEng3Pulled, FireEng3Override, FireEng3M22, FireEng3M15, FireEng3P15, FireEng3P22,
		FireEng4Pulled, FireEng4Override, FireEng4M22, FireEng4M15, FireEng4P15, FireEng4P22,
		FireApuPulled, FireApuOverride, FireApuM22, FireApuM15, FireApuP15, FireApuP22, McpBankLimAuto, McpBankLim5, McpBankLim10, McpBankLim15, McpBankLim20, McpBankLim25,
		CargoCondAirSelBOTH, CargoCondAirSelLA, CargoCondAirSelLF, CargoCondAirSelOFF, CargoCondAirSelHF, CargoCondAirSelHA,
		TFRCp, WxCp, WxTCp, MAPCp, GCCp, WxAUTO, WxLR, WxTEST, TFRFo, WxFo, WxTFo, MAPFo, GCFo, TiltCp, TiltFo, PassOxygenL, PassOxygenR,
		// Circuit Breakers
		P71A_01 = 4'000U, P71A_02, P71A_03, P71A_04, P71A_05, P71A_06, P71A_07, P71A_08, P71A_09, P71A_10, P71A_11, P71A_12, P71A_13,
		P71B_01, P71B_02, P71B_03, P71B_04, P71B_05, P71B_06, P71B_07, P71B_08, P71B_09, P71B_10, P71B_11, P71B_12, P71B_13,
		P71C_01, P71C_02, P71C_03, P71C_04, P71C_05, P71C_06, P71C_07, P71C_08, P71C_09, P71C_10, P71C_11, P71C_12, P71C_13,
		P71D_01, P71D_02, P71D_03, P71D_04, P71D_05, P71D_06, P71D_07, P71D_08, P71D_09, P71D_10, P71D_11, P71D_12, P71D_13,
		P71E_01, P71E_02, P71E_03, P71E_04, P71E_05, P71E_06, P71E_07, P71E_08, P71E_09, P71E_10, P71E_11, P71E_12, P71E_13,
		P71F_01, P71F_02, P71F_03, P71F_04, P71F_05, P71F_06, P71F_07, P71F_08, P71F_09, P71F_10, P71F_11, P71F_12, P71F_13,
		P71G_01, P71G_02, P71G_03, P71G_04, P71G_05, P71G_06, P71G_07, P71G_08, P71G_09, P71G_10, P71G_11, P71G_12, P71G_13,
		P71H_01, P71H_02, P71H_03, P71H_04, P71H_05, P71H_06, P71H_07, P71H_08, P71H_09, P71H_10, P71H_11, P71H_12, P71H_13,
		P71J_01, P71J_02, P71J_03, P71J_04, P71J_05, P71J_06, P71J_07, P71J_08, P71J_09, P71J_10, P71J_11, P71J_12, P71J_13,
		P72A_14, P72A_15, P72A_16, P72A_17, P72A_18, P72A_19, P72A_20, P72A_21, P72A_22, P72A_23, P72A_24, P72A_25, P72A_26,
		P72B_14, P72B_15, P72B_16, P72B_17, P72B_18, P72B_19, P72B_20, P72B_21, P72B_22, P72B_23, P72B_24, P72B_25, P72B_26,
		P72C_14, P72C_15, P72C_16, P72C_17, P72C_18, P72C_19, P72C_20, P72C_21, P72C_22, P72C_23, P72C_24, P72C_25, P72C_26,
		P72D_14, P72D_15, P72D_16, P72D_17, P72D_18, P72D_19, P72D_20, P72D_21, P72D_22, P72D_23, P72D_24, P72D_25, P72D_26,
		P72E_14, P72E_15, P72E_16, P72E_17, P72E_18, P72E_19, P72E_20, P72E_21, P72E_22, P72E_23, P72E_24, P72E_25, P72E_26,
		P72F_14, P72F_15, P72F_16, P72F_17, P72F_18, P72F_19, P72F_20, P72F_21, P72F_22, P72F_23, P72F_24, P72F_25, P72F_26,
		P72G_14, P72G_15, P72G_16, P72G_17, P72G_18, P72G_19, P72G_20, P72G_21, P72G_22, P72G_23, P72G_24, P72G_25, P72G_26,
		P72H_14, P72H_15, P72H_16, P72H_17, P72H_18, P72H_19, P72H_20, P72H_21, P72H_22, P72H_23, P72H_24, P72H_25, P72H_26,
		P72J_14, P72J_15, P72J_16, P72J_17, P72J_18, P72J_19, P72J_20, P72J_21, P72J_22, P72J_23, P72J_24, P72J_25, P72J_26,
		P61C_01, P61C_02, P61C_03, P61C_04, P61C_05, P61C_06, P61C_07, P61C_08, P61C_09,
		P61D_01, P61D_02, P61D_03, P61D_04, P61D_05, P61D_06, P61D_07, P61D_08, P61D_09,
		P61E_01, P61E_02, P61E_03, P61E_04, P61E_05, P61E_06, P61E_07, P61E_08, P61E_09,
		P61F_01, P61F_02, P61F_03, P61F_04, P61F_05, P61F_06, P61F_07, P61F_08, P61F_09,
		P61G_01, P61G_02, P61G_03, P61G_04, P61G_05, P61G_06, P61G_07, P61G_08, P61G_09,
		P61H_01, P61H_02, P61H_03, P61H_04, P61H_05, P61H_06, P61H_07, P61H_08, P61H_09,
		P61J_01, P61J_02, P61J_03, P61J_04, P61J_05, P61J_06, P61J_07, P61J_08, P61J_09,
		P61K_01, P61K_02, P61K_03, P61K_04, P61K_05, P61K_06, P61K_07, P61K_08, P61K_09,
		P61L_01, P61L_02, P61L_03, P61L_04, P61L_05, P61L_06, P61L_07, P61L_08, P61L_09,
		P62C_10, P62C_11, P62C_12, P62C_13, P62C_14, P62C_15, P62C_16, P62C_17, P62C_18,
		P62D_10, P62D_11, P62D_12, P62D_13, P62D_14, P62D_15, P62D_16, P62D_17, P62D_18,
		P62E_10, P62E_11, P62E_12, P62E_13, P62E_14, P62E_15, P62E_16, P62E_17, P62E_18,
		P62F_10, P62F_11, P62F_12, P62F_13, P62F_14, P62F_15, P62F_16, P62F_17, P62F_18,
		P62G_10, P62G_11, P62G_12, P62G_13, P62G_14, P62G_15, P62G_16, P62G_17, P62G_18,
		P62H_10, P62H_11, P62H_12, P62H_13, P62H_14, P62H_15, P62H_16, P62H_17, P62H_18,
		P62J_10, P62J_11, P62J_12, P62J_13, P62J_14, P62J_15, P62J_16, P62J_17, P62J_18,
		P62K_10, P62K_11, P62K_12, P62K_13, P62K_14, P62K_15, P62K_16, P62K_17, P62K_18,
		P62L_10, P62L_11, P62L_12, P62L_13, P62L_14, P62L_15, P62L_16, P62L_17, P62L_18,
		P63C_19, P63C_20, P63C_21, P63C_22, P63C_23, P63C_24, P63C_25, P63C_26, P63C_27,
		P63D_19, P63D_20, P63D_21, P63D_22, P63D_23, P63D_24, P63D_25, P63D_26, P63D_27,
		P63E_19, P63E_20, P63E_21, P63E_22, P63E_23, P63E_24, P63E_25, P63E_26, P63E_27,
		P63F_19, P63F_20, P63F_21, P63F_22, P63F_23, P63F_24, P63F_25, P63F_26, P63F_27,
		P63G_19, P63G_20, P63G_21, P63G_22, P63G_23, P63G_24, P63G_25, P63G_26, P63G_27,
		P63H_19, P63H_20, P63H_21, P63H_22, P63H_23, P63H_24, P63H_25, P63H_26, P63H_27,
		P63J_19, P63J_20, P63J_21, P63J_22, P63J_23, P63J_24, P63J_25, P63J_26, P63J_27,
		P63K_19, P63K_20, P63K_21, P63K_22, P63K_23, P63K_24, P63K_25, P63K_26, P63K_27,
		P63L_19, P63L_20, P63L_21, P63L_22, P63L_23, P63L_24, P63L_25, P63L_26, P63L_27,
		P64C_28, P64C_29, P64C_30, P64C_31, P64C_32, P64C_33, P64C_34, P64C_35, P64C_36,
		P64D_28, P64D_29, P64D_30, P64D_31, P64D_32, P64D_33, P64D_34, P64D_35, P64D_36,
		P64E_28, P64E_29, P64E_30, P64E_31, P64E_32, P64E_33, P64E_34, P64E_35, P64E_36,
		P64F_28, P64F_29, P64F_30, P64F_31, P64F_32, P64F_33, P64F_34, P64F_35, P64F_36,
		P64G_28, P64G_29, P64G_30, P64G_31, P64G_32, P64G_33, P64G_34, P64G_35, P64G_36,
		P64H_28, P64H_29, P64H_30, P64H_31, P64H_32, P64H_33, P64H_34, P64H_35, P64H_36,
		P64J_28, P64J_29, P64J_30, P64J_31, P64J_32, P64J_33, P64J_34, P64J_35, P64J_36,
		P64K_28, P64K_29, P64K_30, P64K_31, P64K_32, P64K_33, P64K_34, P64K_35, P64K_36,
		P64L_28, P64L_29, P64L_30, P64L_31, P64L_32, P64L_33, P64L_34, P64L_35, P64L_36,
		P65A_01, P65A_02, P65A_03, P65A_04, P65A_05, P65A_06, P65A_07, P65A_08, P65A_09, P65A_10, P65A_11, P65A_12, P65A_13, P65A_14, P65A_15, P65A_16, P65A_17, P65A_18,
		P65B_01, P65B_02, P65B_03, P65B_04, P65B_05, P65B_06, P65B_07, P65B_08, P65B_09, P65B_10, P65B_11, P65B_12, P65B_13, P65B_14, P65B_15, P65B_16, P65B_17, P65B_18,
		P66A_19, P66A_20, P66A_21, P66A_22, P66A_23, P66A_24, P66A_25, P66A_26, P66A_27, P66A_28, P66A_29, P66A_30, P66A_31, P66A_32, P66A_33, P66A_34, P66A_35, P66A_36,
		P66B_19, P66B_20, P66B_21, P66B_22, P66B_23, P66B_24, P66B_25, P66B_26, P66B_27, P66B_28, P66B_29, P66B_30, P66B_31, P66B_32, P66B_33, P66B_34, P66B_35, P66B_36,
		AutobrVirtual = 4700U, GearLockOvrdVirtual, EngStartSw1Virtual, EngStartSw2Virtual, EngStartSw3Virtual, EngStartSw4Virtual,
		FireEng1Virtual, FireEng2Virtual, FireEng3Virtual, FireEng4Virtual,
		GainCpMin, GainCpM6, GainCpM4, GainCpM3, GainCpM2, GainCpM1, GainCpNeu, GainCp2, GainCp4, GainCpMax,
		GainFoMin, GainFoM6, GainFoM4, GainFoM3, GainFoM2, GainFoM1, GainFoNeu, GainFo2, GainFo4, GainFoMax,
		OutFloValveL, OutFloValveR, CabinAltitude, EvacSigPilot, EvacSigFA,
		Tla1Virtual, Tla2Virtual, Tla3Virtual, Tla4Virtual, TlaMotor, FireApuVirtual, CallPanelVirtual, 
		LtIndTestVirtual, AileronsVirtual, ElevatorVirtual, RudderVirtual, ToeBrakeLeftVirtual, ToeBrakeRightVirtual,
		ParkBrkLevVirtual,
    
			PitchRad= 4880U, BankRad, TrueHeading, Altitude, TAS, Latitude, Longitude,
		
		// LCD info far from Qs457
		CallPanelDisp = 4887U,

		// Cabin temps
		CabTempTarFD = 4890U, CabTempActFD, CabTempTarUD, CabTempActUD, CabTempTarCR, CabTempActCR, CabTempTarMdCarFWD, CabTempActMdCarFWD, CabTempTarMdCarAFT, CabTempActMdCarAFT,
		CabTempTarLdCarFWD, CabTempActLdCarFWD, CabTempTarLdCarAFT, CabTempActLdCarAFT, CabTempTarA, CabTempActA, CabTempTarB, CabTempActB, CabTempTarC, CabTempActC,
		CabTempTarD, CabTempActD, CabTempTarE, CabTempActE, CabTempTarLdCarB, CabTempActLdCarB, CabTempMasterSet,
		
		// MdtVoltages
		nonDimC358 = 4920U, nonDimC614, nonDimC122, nonDimC17, directTowBatLt, directIrsBatLt, dimRelayK2a, dimRelayK2b, dimRelayK4a,
		dimRelayK4b, dimRelayK6a, dimRelayK6b, dimRelayK8a, dimRelayK8b, extAvailTest1, extAvailTest2,
		
		// LtVoltages
		domeLight, mapLightL, mapLightR, aisleFlood, mainFloodL, mainFloodR, gT38, gT40, gT44, gR8098ab, gR8098c,
		gR8098d, gR7737ab, gR7737d, gDivAislePnlT144, gDivAislePnlT951, gT137, gT961, gR7736, gT77, gHydInd, gT102,
		
		// QS480 sub vars
		AilOutbLeft = 4'980U, AilInbLeft, AilInbRight, AilOutbRight, ElevOutbLeft, ElevInbLeft, ElevInbRight, ElevOutbRight, RudderUp, RudderLow,
		
		// Qs483 sub vars
		PhysIAS = 4'990, PhysOAT, PhysTAT, CompWndDir, CompWndSpd, MagVar,
		
		// Qs321 subvars
		Dummy1, pitchErrAdd, bankErrAdd, gyroRpm,

		// Qi ctrl variables, must always be Qi + 3000, for for 0 ..31, 38 and 179 .. 181 
		CfgVariantCtrl = 5'000U, CfgEngineModelCtrl, CfgAdfUpCtrl, CfgAltnEfisSwCtrl, CfgMlsSwCtrl, CfgLcdIdsCtrl, CfgStbyInstrCtrl, CfgBelowClkCpCtrl, CfgBelowClkFoCtrl, CfgIrsAutoCtrl,
		CfgAdcCtrl, CfgAutobrFrontCtrl, CfgLcdMcpCtrl, CfgMachShortCtrl, CfgStbyCompLtCpCtrl, CfgLightsOnUpCtrl, CfgTaxiLightCtrl, CfgHydAuxPump1Ctrl, CfgHyd23ACCtrl, CfgHydDemFlapsCtrl,
		CfgAutoStartTypeCtrl, CfgNaiAutoCtrl, CfgWaiAutoCtrl, CfgFuelAuxCtrl, CfgFuelHstCtrl, CfgJettisonMlwCtrl, CfgFuelHydMecPmpCtrl, CfgWbsCtrl, CfgConIgnHiIdleCtrl, CfgNdRwyLimCtrl,
		CfgPinProgCtrl, CfgEgpwsCtrl = 5031, CfgStdbyBaro = 5038,
		CallFrCabinCtrl = 5102,	SimPausedCtrl = 5129,  
		AntiIceFluidCtrl = 5178, DoorComBitsCtrl = 5179, DoorOpenBitsCtrl, DoorManBitsCtrl = 5181,
		FuelTypeCtrl = 5192, RefuelingCtrl = 5220, SelCduMenuCtrl = 5230, WxSlowTransitCtrl = 5235 /* ought to be 5243, but never mind */,

		// Qs Malfunctions
		MfAilLockout = 5237, MfFlapCtrl, MfFlapLe, MfFlapTeOutL, MfFlapTeInL, MfFlapTeInR, MfFlapTeOutR, MfGearNose, MfGearWingL,
		MfGearWingR, MfGearBodyL, MfGearBodyR, MfGearTire, MfIceDetect, MfPitotLoL, MfPitotUpL, MfPitotLoR, MfPitotUpR,
		MfStabTrimMotion, MfStabTrimRunaway, MfDuctLeakL, MfDuctLeakC, MfDuctLeakR, MfBleedOvht1, MfBleedOvht2, MfBleedOvht3,
		MfBleedOvht4, MfCabDecomp, MfCabExplo, MfEquipOvht, MfNai1, MfNai2, MfNai3, MfNai4, MfPack1, MfPack2, MfPack3,
		MfAltAlert, MfAltCall, MfConfigAlert, MfEicasDsp, MfIduCtrUpr, MfIduCtrLwr, MfIndN1Rev1, MfIndN1Rev2, MfIndN1Rev3,
		MfIndN1Rev4, MfIndEgtFf1, MfIndEgtFf2, MfIndEgtFf3, MfIndEgtFf4, MfMawea, MfTcasNd, MfTcasRa, MfWindshear,
		MfIdgOil1, MfIdgOil2, MfIdgOil3, MfIdgOil4, MfAcBus1, MfAcBus2, MfAcBus3, MfAcBus4, MfBatBusMn, MfBatBusAp,
		MfMnBatOvht, MfApBatOvht, MfDcBus1, MfDcBus2, MfDcBus3, MfDcBus4, MfStrike, MfStall1, MfStall2, MfStall3, MfStall4,
		MfFlameOut1, MfFlameOut2, MfFlameOut3, MfFlameOut4, MfFod1, MfFod2, MfFod3, MfFod4, MfIgnit1, MfIgnit2, MfIgnit3,
		MfIgnit4, MfLowOilPrSw1, MfLowOilPrSw2, MfLowOilPrSw3, MfLowOilPrSw4, MfOilPress1, MfOilPress2, MfOilPress3,
		MfOilPress4, MfOilTemp1, MfOilTemp2, MfOilTemp3, MfOilTemp4, MfSquib1, MfSquib2, MfSquib3, MfSquib4, MfAfolts1,
		MfAfolts2, MfAfolts3, MfAfolts4, MfDetLp1, MfDetLp2, MfDetLp3, MfDetLp4, MfFireApu, MfFireMdDk, MfFireLoAft,
		MfFireLoFwd, MfFireWheel, MfFireEn1bt, MfFireEn2bt, MfFireEn3bt, MfFireEn4bt, MfFireEn1nb, MfFireEn2nb, MfFireEn3nb,
		MfFireEn4nb, MfOvhtNac1, MfOvhtNac2, MfOvhtNac3, MfOvhtNac4, MfFuelLkE1, MfFuelLkE2, MfFuelLkE3, MfFuelLkE4, MfFuelTkCt,
		MfFuelTk1, MfFuelTk2, MfFuelTk3, MfFuelTk4, MfFuelPumpC, MfFuelPump1, MfFuelPump2, MfFuelPump3,
		MfFuelPump4, MfFuelPumpJ2, MfFuelPumpJ3, MfFuelPumpS, MfFuelTemp, MfHydim1, MfHydim2, MfHydim3, MfHydim4,
		MfHydLeak1, MfHydLeak2, MfHydLeak3, MfHydLeak4, MfHydOvht1, MfHydOvht2, MfHydOvht3, MfHydOvht4, MfHydPump1,
		MfHydPump2, MfHydPump3, MfHydPump4, MfRsvr12, MfRsvr34, MfFccL, MfFccC, MfFccR, MfFmcL, MfFmcR, MfGpsSignal,
		MfGndStaLoc, MfGndStaGs, MfIduInbdCp, MfIduOutbdCp, MfIduInbdFo, MfIduOutbdFo, MfIrsAtt, MfIrsDrift, MfIrsFail,
		MfRcpL, MfRcpC, MfRcpR, MfStby,

		// Qs  Weather zones
		WxB_hiCloudCov, WxB_hiCloudTop, WxB_hiCloudBase, WxB_loCloudCov, WxB_loCloudTop, WxB_loCloudBase,
		WxB_turbIntensity, WxB_turbTop, WxB_turbBase, WxB_cbCloudCov, WxB_cbCloudTop, WxB_cbCloudBase,
		WxB_microburstMode, WxB_microburstRandom, WxB_microburstOutflow, WxB_inversionOn, WxB_inversionTop, WxB_inversionTmp,
		WxB_arptWindVarEtc, WxB_arptWindGust, WxB_visibMtrs, WxB_precipLevel, WxB_surfaceTmp, WxB_QNH,

		Wx1_hiCloudCov, Wx1_hiCloudTop, Wx1_hiCloudBase, Wx1_loCloudCov, Wx1_loCloudTop, Wx1_loCloudBase,
		Wx1_turbIntensity, Wx1_turbTop, Wx1_turbBase, Wx1_cbCloudCov, Wx1_cbCloudTop, Wx1_cbCloudBase,
		Wx1_microburstMode, Wx1_microburstRandom, Wx1_microburstOutflow, Wx1_inversionOn, Wx1_inversionTop, Wx1_inversionTmp,
		Wx1_arptWindVarEtc, Wx1_arptWindGust, Wx1_visibMtrs, Wx1_precipLevel, Wx1_surfaceTmp, Wx1_QNH,

		Wx2_hiCloudCov, Wx2_hiCloudTop, Wx2_hiCloudBase, Wx2_loCloudCov, Wx2_loCloudTop, Wx2_loCloudBase,
		Wx2_turbIntensity, Wx2_turbTop, Wx2_turbBase, Wx2_cbCloudCov, Wx2_cbCloudTop, Wx2_cbCloudBase,
		Wx2_microburstMode, Wx2_microburstRandom, Wx2_microburstOutflow, Wx2_inversionOn, Wx2_inversionTop, Wx2_inversionTmp,
		Wx2_arptWindVarEtc, Wx2_arptWindGust, Wx2_visibMtrs, Wx2_precipLevel, Wx2_surfaceTmp, Wx2_QNH,

		Wx3_hiCloudCov, Wx3_hiCloudTop, Wx3_hiCloudBase, Wx3_loCloudCov, Wx3_loCloudTop, Wx3_loCloudBase,
		Wx3_turbIntensity, Wx3_turbTop, Wx3_turbBase, Wx3_cbCloudCov, Wx3_cbCloudTop, Wx3_cbCloudBase,
		Wx3_microburstMode, Wx3_microburstRandom, Wx3_microburstOutflow, Wx3_inversionOn, Wx3_inversionTop, Wx3_inversionTmp,
		Wx3_arptWindVarEtc, Wx3_arptWindGust, Wx3_visibMtrs, Wx3_precipLevel, Wx3_surfaceTmp, Wx3_QNH,

		Wx4_hiCloudCov, Wx4_hiCloudTop, Wx4_hiCloudBase, Wx4_loCloudCov, Wx4_loCloudTop, Wx4_loCloudBase,
		Wx4_turbIntensity, Wx4_turbTop, Wx4_turbBase, Wx4_cbCloudCov, Wx4_cbCloudTop, Wx4_cbCloudBase,
		Wx4_microburstMode, Wx4_microburstRandom, Wx4_microburstOutflow, Wx4_inversionOn, Wx4_inversionTop, Wx4_inversionTmp,
		Wx4_arptWindVarEtc, Wx4_arptWindGust, Wx4_visibMtrs, Wx4_precipLevel, Wx4_surfaceTmp, Wx4_QNH,

		Wx5_hiCloudCov, Wx5_hiCloudTop, Wx5_hiCloudBase, Wx5_loCloudCov, Wx5_loCloudTop, Wx5_loCloudBase,
		Wx5_turbIntensity, Wx5_turbTop, Wx5_turbBase, Wx5_cbCloudCov, Wx5_cbCloudTop, Wx5_cbCloudBase,
		Wx5_microburstMode, Wx5_microburstRandom, Wx5_microburstOutflow, Wx5_inversionOn, Wx5_inversionTop, Wx5_inversionTmp,
		Wx5_arptWindVarEtc, Wx5_arptWindGust, Wx5_visibMtrs, Wx5_precipLevel, Wx5_surfaceTmp, Wx5_QNH,

		Wx6_hiCloudCov, Wx6_hiCloudTop, Wx6_hiCloudBase, Wx6_loCloudCov, Wx6_loCloudTop, Wx6_loCloudBase,
		Wx6_turbIntensity, Wx6_turbTop, Wx6_turbBase, Wx6_cbCloudCov, Wx6_cbCloudTop, Wx6_cbCloudBase,
		Wx6_microburstMode, Wx6_microburstRandom, Wx6_microburstOutflow, Wx6_inversionOn, Wx6_inversionTop, Wx6_inversionTmp,
		Wx6_arptWindVarEtc, Wx6_arptWindGust, Wx6_visibMtrs, Wx6_precipLevel, Wx6_surfaceTmp, Wx6_QNH,

		Wx7_hiCloudCov, Wx7_hiCloudTop, Wx7_hiCloudBase, Wx7_loCloudCov, Wx7_loCloudTop, Wx7_loCloudBase,
		Wx7_turbIntensity, Wx7_turbTop, Wx7_turbBase, Wx7_cbCloudCov, Wx7_cbCloudTop, Wx7_cbCloudBase,
		Wx7_microburstMode, Wx7_microburstRandom, Wx7_microburstOutflow, Wx7_inversionOn, Wx7_inversionTop, Wx7_inversionTmp,
		Wx7_arptWindVarEtc, Wx7_arptWindGust, Wx7_visibMtrs, Wx7_precipLevel, Wx7_surfaceTmp, Wx7_QNH,

		TankMain1, TankMain2,	TankMain3, TankMain4,	TankReserve2,	TankReserve3,	TankCenter,	TankStab, TankAux, 	RefgPres,	FuelTemp,
		IceWingL, IceWingR, IceNac1, IceNac2, IceNac3, IceNac4, Iced,

    L_ActVHFL = 5631, L_StbVHFL, L_ActVHFC, L_StbVHFC, L_ActVHLR, L_StbVHFR, L_ActHFL, L_StbHFL, L_ActHFR, L_StbHFR, L_SenHFL, L_SenHFR, L_AMActHFL, L_AMActHFR,
    C_ActVHFL = 5651, C_StbVHFL, C_ActVHFC, C_StbVHFC, C_ActVHLR, C_StbVHFR, C_ActHFL, C_StbHFL, C_ActHFR, C_StbHFR, C_SenHFL, C_SenHFR, C_AMActHFL, C_AMActHFR,
    R_ActVHFL = 5671, R_StbVHFL, R_ActVHFC, R_StbVHFC, R_ActVHLR, R_StbVHFR, R_ActHFL, R_StbHFL, R_ActHFR, R_StbHFR, R_SenHFL, R_SenHFR, R_AMActHFL, R_AMActHFR,

		// Qs448 and 449 elements
		EfisActLhPa = 5685, EfisActLBaro, EfisActRhPa, EfisActRBaro,
		
		QCODE_DUMMY_END
	};

	[[nodiscard]] constexpr auto gf_qcodeIndex(const Qcode qcode) noexcept -> size_t {
		return static_cast<size_t>(qcode);
	}

	[[nodiscard]] constexpr auto gf_qcodeNumber(const Qcode qcode, const Qcode base) noexcept -> uint32_t {
		return static_cast<uint32_t>(qcode) - static_cast<uint32_t>(base);
	}

	[[nodiscard]] constexpr auto gf_isQsQcode(const Qcode qcode) noexcept -> bool {
		return qcode < Qcode::Qh0;
	}

	struct WeatherZone {
		std::string_view prefix;
		Qcode first;
		Qcode last;
	};

	inline constexpr std::array kWeatherZones{
		WeatherZone{"WxB", Qcode::WxB_hiCloudCov, Qcode::WxB_QNH},
		WeatherZone{"Wx1", Qcode::Wx1_hiCloudCov, Qcode::Wx1_QNH},
		WeatherZone{"Wx2", Qcode::Wx2_hiCloudCov, Qcode::Wx2_QNH},
		WeatherZone{"Wx3", Qcode::Wx3_hiCloudCov, Qcode::Wx3_QNH},
		WeatherZone{"Wx4", Qcode::Wx4_hiCloudCov, Qcode::Wx4_QNH},
		WeatherZone{"Wx5", Qcode::Wx5_hiCloudCov, Qcode::Wx5_QNH},
		WeatherZone{"Wx6", Qcode::Wx6_hiCloudCov, Qcode::Wx6_QNH},
		WeatherZone{"Wx7", Qcode::Wx7_hiCloudCov, Qcode::Wx7_QNH}
	};
	static_assert(kWeatherZones.size() == gf_qcodeNumber(Qcode::Qs335, Qcode::Qs328) + 1);

	auto gf_Qcode2Str(const Qcode qcode) -> std::string;  // in vars.cpp

	using QcodeVector = std::vector<Qcode>;
	using QcodeSet = std::set<Qcode>;
}  // namespace nwk

