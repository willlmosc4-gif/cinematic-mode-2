#include "mod/MyMod.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

namespace clange_me {

namespace {
const char *kUiSans =
    R"(<path fill='#000000' d='M10 8h104v6h-104zM2 14h120v2h-120zM106 16h16v7h-16zM2 16h16v7h-16zM2 23h15v1h-15zM107 23h15v1h-15zM71 35h1v1h-1zM26 35h1v1h-1zM32 35h1v1h-1zM93 35h1v1h-1zM65 35h1v1h-1zM30 82h1v1h-1zM114 24h8v88h-8zM2 24h8v88h-8zM2 112h15v1h-15zM106 112h16v6h-16zM2 113h16v5h-16zM2 118h112v2h-112zM10 120h104v6h-104z'/><path fill='#101010' d='M106 23h1v1h-1zM17 23h1v1h-1zM94 35h1v1h-1zM87 35h6v1h-6zM66 35h5v1h-5zM27 35h5v1h-5zM26 36h7v33h-7zM65 36h7v34h-7zM26 69h8v6h-8zM64 70h8v5h-8zM63 75h8v2h-8zM27 75h8v2h-8zM27 77h9v1h-9zM62 77h9v1h-9zM62 78h8v1h-8zM28 78h9v2h-9zM61 79h9v1h-9zM60 80h9v1h-9zM29 80h9v1h-9zM58 81h11v1h-11zM29 81h11v1h-11zM31 82h10v1h-10zM57 82h11v1h-11zM31 83h13v1h-13zM54 83h13v1h-13zM31 84h36v1h-36zM32 85h34v1h-34zM34 86h30v1h-30zM35 87h28v1h-28zM87 36h8v53h-8zM37 88h24v1h-24zM41 89h17v1h-17zM87 89h7v1h-7zM46 90h7v1h-7zM106 96h8v16h-8zM17 112h1v1h-1z'/><path fill='#3b3b3b' d='M26 34h7v1h-7zM65 34h7v1h-7zM87 34h8v1h-8zM25 35h1v1h-1zM33 35h1v34h-1zM64 35h1v35h-1zM34 74h1v1h-1zM63 74h1v1h-1zM71 75h1v1h-1zM26 75h1v1h-1zM35 76h1v1h-1zM62 76h1v1h-1zM27 78h1v1h-1zM61 78h1v1h-1zM70 78h1v1h-1zM60 79h1v1h-1zM37 79h1v1h-1zM38 80h1v1h-1zM28 80h1v1h-1zM59 80h1v1h-1zM69 80h1v1h-1zM29 82h1v1h-1zM41 82h1v1h-1zM56 82h1v1h-1zM68 82h1v1h-1zM52 83h2v1h-2zM44 83h2v1h-2zM30 83h1v1h-1zM67 83h1v1h-1zM33 86h1v1h-1zM64 86h1v1h-1zM61 88h1v1h-1zM94 89h1v1h-1zM58 89h1v1h-1zM39 89h2v1h-2zM44 90h2v1h-2zM53 90h2v1h-2zM10 111h1v1h-1zM18 102h88v16h-88z'/><path fill='#515151' d='M105 16h1v1h-1zM18 16h1v1h-1zM10 24h1v1h-1zM113 24h1v1h-1zM33 34h1v1h-1zM64 34h1v1h-1zM72 34h1v38h-1zM25 36h1v36h-1zM63 73h1v1h-1zM34 73h1v1h-1zM26 76h1v1h-1zM71 76h1v1h-1zM70 79h1v1h-1zM42 82h1v1h-1zM55 82h1v1h-1zM46 83h6v1h-6zM63 87h1v1h-1zM34 87h1v1h-1zM36 88h1v1h-1zM59 89h1v1h-1zM42 90h2v1h-2zM55 90h1v1h-1zM113 95h1v1h-1zM10 96h8v15h-8zM11 111h7v1h-7z'/><path fill='#686868' d='M19 16h86v1h-86zM18 17h88v7h-88zM98 24h15v1h-15zM11 24h15v1h-15zM98 25h16v5h-16zM10 25h16v7h-16zM25 34h1v1h-1zM34 71h1v2h-1zM63 71h1v2h-1zM25 72h1v2h-1zM72 72h1v2h-1zM35 75h1v1h-1zM62 75h1v1h-1zM61 77h1v1h-1zM36 77h1v1h-1zM71 77h1v1h-1zM26 77h1v1h-1zM27 79h1v1h-1zM28 81h1v1h-1zM57 81h1v1h-1zM69 81h1v1h-1zM40 81h1v1h-1zM54 82h1v1h-1zM43 82h1v1h-1zM30 84h1v1h-1zM67 84h1v1h-1zM31 85h1v1h-1zM66 85h1v1h-1zM106 30h8v58h-8zM10 32h10v56h-10zM86 34h1v56h-1zM38 89h1v1h-1zM41 90h1v1h-1zM87 90h1v1h-1zM93 90h1v1h-1zM56 90h1v1h-1zM49 91h1v1h-1zM98 88h16v7h-16zM10 88h16v8h-16zM98 95h15v1h-15zM18 96h88v6h-88z'/><path fill='#808080' d='M26 24h72v6h-72zM26 30h80v2h-80zM20 32h86v2h-86zM34 34h30v37h-30zM73 34h13v40h-13zM20 34h5v40h-5zM35 71h28v4h-28zM36 75h26v2h-26zM72 74h14v4h-14zM20 74h6v4h-6zM37 77h24v2h-24zM20 78h7v2h-7zM71 78h15v2h-15zM38 79h22v1h-22zM39 80h20v1h-20zM70 80h16v2h-16zM20 80h8v2h-8zM41 81h16v1h-16zM69 82h17v1h-17zM44 82h10v1h-10zM20 82h9v1h-9zM68 83h18v2h-18zM20 83h10v2h-10zM67 85h19v1h-19zM20 85h11v1h-11zM65 86h21v1h-21zM20 86h13v1h-13zM95 34h11v54h-11zM64 87h22v1h-22zM20 87h14v1h-14zM62 88h24v1h-24zM26 88h10v1h-10zM95 88h3v2h-3zM60 89h26v1h-26zM26 89h12v1h-12zM88 90h5v1h-5zM57 90h30v1h-30zM94 90h4v1h-4zM26 90h15v1h-15zM50 91h48v1h-48zM26 91h23v1h-23zM26 92h72v4h-72z'/>)";
const char *kUiBlocky =
    R"(<path fill='#000000' d='M10 8h104v6h-104zM2 14h120v2h-120zM106 16h16v8h-16zM2 16h16v8h-16zM60 34h10v50h-10zM28 34h10v50h-10zM86 34h10v58h-10zM38 84h22v8h-22zM114 24h8v88h-8zM2 24h8v88h-8zM106 112h16v6h-16zM2 112h16v6h-16zM2 118h112v2h-112zM10 120h104v6h-104z'/><path fill='#101010' d='M106 96h8v16h-8z'/><path fill='#3b3b3b' d='M18 102h88v16h-88z'/><path fill='#515151' d='M10 96h8v16h-8z'/><path fill='#686868' d='M18 16h88v8h-88zM98 24h16v6h-16zM10 24h16v8h-16zM106 30h8v58h-8zM10 32h10v56h-10zM98 88h16v8h-16zM10 88h16v8h-16zM18 96h88v6h-88z'/><path fill='#808080' d='M26 24h72v6h-72zM26 30h80v2h-80zM20 32h86v2h-86zM38 34h22v50h-22zM70 34h16v50h-16zM20 34h8v50h-8zM96 34h10v54h-10zM20 84h18v4h-18zM60 84h26v8h-26zM26 88h12v4h-12zM96 88h2v4h-2zM26 92h72v4h-72z'/>)";
const char *kBarsBlocky =
    R"(<path fill='#000000' d='M9 1h110v6h-110zM1 7h118v1h-118zM1 8h126v1h-126zM1 9h122v1h-122zM125 9h2v1h-2zM1 10h126v1h-126zM1 11h1v1h-1zM3 11h16v1h-16zM109 11h18v5h-18zM1 12h18v7h-18zM109 16h17v4h-17zM2 19h17v1h-17zM117 20h9v2h-9zM117 22h10v13h-10zM94 38h14v5h-14zM67 38h15v5h-15zM49 38h10v5h-10zM22 38h15v6h-15zM60 43h4v7h-4zM67 43h4v7h-4zM45 43h4v7h-4zM82 43h4v7h-4zM90 43h4v7h-4zM22 44h4v6h-4zM37 44h4v6h-4zM94 50h10v5h-10zM22 50h15v5h-15zM45 50h19v5h-19zM67 50h15v5h-15zM117 35h9v32h-9zM22 55h4v18h-4zM104 55h4v18h-4zM37 55h4v18h-4zM90 67h4v6h-4zM22 73h19v1h-19zM60 55h4v24h-4zM67 55h4v24h-4zM45 55h4v24h-4zM82 55h4v24h-4zM94 73h10v6h-10zM22 74h16v6h-16zM2 20h8v78h-8zM1 98h9v12h-9zM117 67h10v44h-10zM1 110h18v6h-18zM109 111h18v5h-18zM1 116h126v2h-126zM1 118h118v2h-118zM9 120h110v6h-110z'/><path fill='#101010' d='M123 9h1v1h-1zM2 11h1v1h-1zM126 16h1v6h-1zM126 35h1v1h-1zM126 50h1v17h-1zM1 19h1v79h-1zM109 93h8v18h-8z'/><path fill='#3b3b3b' d='M124 9h1v1h-1zM126 36h1v14h-1zM18 100h91v10h-91zM19 110h90v6h-90z'/><path fill='#515151' d='M10 93h9v7h-9zM10 100h8v10h-8z'/><path fill='#686868' d='M19 11h90v9h-90zM101 20h16v6h-16zM10 20h17v8h-17zM109 26h8v59h-8zM10 28h11v57h-11zM10 85h17v8h-17zM101 85h16v8h-16zM19 93h90v7h-90z'/><path fill='#808080' d='M27 20h74v6h-74zM27 26h82v2h-82zM21 28h88v10h-88zM37 38h12v5h-12zM59 38h8v5h-8zM82 38h12v5h-12zM108 38h1v5h-1zM37 43h8v1h-8zM94 43h15v7h-15zM86 43h4v7h-4zM71 43h11v7h-11zM49 43h11v7h-11zM41 44h4v6h-4zM26 44h11v6h-11zM37 50h8v5h-8zM82 50h12v5h-12zM104 50h5v5h-5zM86 55h18v12h-18zM108 55h1v18h-1zM26 55h11v18h-11zM94 67h10v6h-10zM86 67h4v6h-4zM41 55h4v19h-4zM64 43h3v36h-3zM71 55h11v24h-11zM49 55h11v24h-11zM86 73h8v6h-8zM104 73h5v6h-5zM38 74h7v5h-7zM21 38h1v42h-1zM38 79h71v1h-71zM21 80h88v5h-88zM27 85h74v8h-74z'/>)";
const char *kBarsSans =
    R"(<path fill='#000000' d='M9 1h110v6h-110zM1 7h118v1h-118zM1 8h126v1h-126zM1 9h122v1h-122zM125 9h2v1h-2zM1 10h126v1h-126zM109 11h18v6h-18zM1 11h18v8h-18zM109 17h17v2h-17zM110 19h16v1h-16zM2 19h16v1h-16zM117 20h9v2h-9zM117 22h10v13h-10zM53 37h1v1h-1zM55 37h1v1h-1zM94 39h1v1h-1zM104 40h1v1h-1zM93 40h1v1h-1zM83 41h1v1h-1zM91 44h1v1h-1zM55 46h1v2h-1zM52 47h1v1h-1zM72 43h1v7h-1zM26 45h1v6h-1zM51 52h1v1h-1zM36 54h1v1h-1zM59 55h1v1h-1zM83 55h1v1h-1zM92 55h1v1h-1zM82 56h1v1h-1zM100 56h1v1h-1zM36 57h1v1h-1zM37 58h1v1h-1zM103 59h1v1h-1zM47 59h1v1h-1zM81 60h1v1h-1zM82 62h1v1h-1zM46 63h1v1h-1zM36 63h1v1h-1zM39 63h1v2h-1zM117 35h9v31h-9zM104 71h1v1h-1zM63 72h1v1h-1zM85 72h1v1h-1zM37 73h1v1h-1zM36 74h1v1h-1zM23 72h1v4h-1zM90 75h1v1h-1zM102 75h1v1h-1zM69 70h1v7h-1zM64 76h1v1h-1zM61 76h1v1h-1zM101 76h1v1h-1zM45 76h1v1h-1zM43 76h1v1h-1zM84 77h1v1h-1zM86 77h1v1h-1zM100 77h1v1h-1zM117 66h10v27h-10zM113 93h14v2h-14zM116 95h1v1h-1zM2 20h8v78h-8zM1 98h9v12h-9zM118 95h9v16h-9zM1 110h17v1h-17zM109 111h18v5h-18zM1 111h18v5h-18zM9 116h118v1h-118zM1 116h7v1h-7zM1 117h1v1h-1zM3 117h124v1h-124zM1 118h118v2h-118zM9 120h110v6h-110z'/><path fill='#101010' d='M123 9h1v1h-1zM18 19h1v1h-1zM109 19h1v1h-1zM126 17h1v5h-1zM126 35h1v1h-1zM24 36h4v1h-4zM23 37h12v1h-12zM70 37h1v1h-1zM54 37h1v1h-1zM69 38h12v1h-12zM23 38h14v1h-14zM95 38h7v1h-7zM52 38h4v2h-4zM69 39h14v1h-14zM95 39h9v1h-9zM23 39h15v2h-15zM69 40h15v1h-15zM94 40h10v1h-10zM52 40h5v2h-5zM69 41h14v1h-14zM33 41h6v1h-6zM92 41h13v2h-13zM69 42h4v1h-4zM34 42h5v1h-5zM78 42h7v1h-7zM51 42h6v2h-6zM102 43h3v1h-3zM35 43h4v1h-4zM91 43h5v1h-5zM23 41h4v4h-4zM80 43h5v2h-5zM92 44h3v1h-3zM103 44h1v1h-1zM51 44h7v2h-7zM91 45h4v1h-4zM35 44h5v3h-5zM50 46h3v1h-3zM56 46h2v2h-2zM50 47h2v1h-2zM36 47h4v1h-4zM35 48h5v1h-5zM50 48h3v1h-3zM69 43h3v7h-3zM55 48h4v2h-4zM23 45h3v6h-3zM81 45h5v6h-5zM90 46h5v5h-5zM49 49h4v2h-4zM35 49h4v3h-4zM56 50h3v2h-3zM49 51h3v1h-3zM91 51h5v2h-5zM34 52h4v1h-4zM49 52h2v1h-2zM81 51h4v3h-4zM23 51h4v3h-4zM91 53h6v1h-6zM33 53h5v1h-5zM56 52h4v3h-4zM48 53h4v2h-4zM91 54h8v1h-8zM80 54h5v1h-5zM69 50h4v6h-4zM56 55h3v1h-3zM78 55h5v1h-5zM48 55h3v2h-3zM93 55h7v2h-7zM57 56h3v1h-3zM23 54h13v4h-13zM69 56h13v2h-13zM93 57h10v1h-10zM47 57h4v2h-4zM23 58h14v1h-14zM94 58h9v1h-9zM57 57h4v3h-4zM69 58h12v2h-12zM48 59h3v1h-3zM96 59h7v1h-7zM33 59h6v1h-6zM34 60h5v1h-5zM97 60h8v1h-8zM47 60h3v1h-3zM75 60h6v1h-6zM58 60h3v1h-3zM98 61h7v1h-7zM77 61h6v1h-6zM35 61h5v1h-5zM58 61h4v1h-4zM46 61h4v1h-4zM46 62h16v1h-16zM78 62h4v1h-4zM36 62h4v1h-4zM100 62h5v1h-5zM47 63h15v1h-15zM100 63h6v1h-6zM37 63h2v1h-2zM79 63h5v2h-5zM46 64h16v1h-16zM36 64h3v1h-3zM126 50h1v16h-1zM80 65h4v1h-4zM101 64h5v3h-5zM45 65h18v2h-18zM80 66h5v2h-5zM102 67h4v1h-4zM45 67h4v1h-4zM36 65h4v4h-4zM69 60h4v10h-4zM59 67h4v3h-4zM81 68h4v2h-4zM101 68h5v2h-5zM35 69h5v2h-5zM81 70h5v1h-5zM101 70h4v1h-4zM23 59h4v13h-4zM44 68h4v4h-4zM60 70h4v2h-4zM34 71h5v1h-5zM82 71h4v1h-4zM90 71h2v1h-2zM101 71h3v1h-3zM60 72h3v1h-3zM90 72h4v1h-4zM24 72h15v1h-15zM82 72h3v1h-3zM100 72h5v1h-5zM82 73h4v1h-4zM99 73h5v1h-5zM24 73h13v1h-13zM60 73h4v1h-4zM90 73h5v1h-5zM82 74h5v1h-5zM89 74h15v1h-15zM43 72h4v4h-4zM61 74h4v2h-4zM24 74h12v2h-12zM91 75h11v1h-11zM70 70h3v7h-3zM83 75h4v2h-4zM91 76h10v1h-10zM62 76h2v1h-2zM42 76h1v1h-1zM44 76h1v1h-1zM102 76h1v1h-1zM23 76h11v1h-11zM69 77h4v1h-4zM85 77h1v1h-1zM83 77h1v1h-1zM93 77h7v1h-7zM61 77h4v1h-4zM87 77h1v1h-1zM95 78h4v1h-4zM109 93h4v2h-4zM109 95h7v1h-7zM117 95h1v1h-1zM1 19h1v79h-1zM109 96h9v15h-9zM18 110h1v1h-1zM8 116h1v1h-1zM2 117h1v1h-1z'/><path fill='#3b3b3b' d='M124 9h1v1h-1zM28 36h5v1h-5zM23 36h1v1h-1zM35 37h1v1h-1zM97 37h3v1h-3zM69 37h1v1h-1zM71 37h8v1h-8zM52 37h1v1h-1zM81 38h1v1h-1zM94 38h1v1h-1zM102 38h1v1h-1zM56 38h1v2h-1zM104 39h1v1h-1zM93 39h1v1h-1zM92 40h1v1h-1zM38 40h1v1h-1zM105 40h1v2h-1zM32 41h1v1h-1zM84 41h1v1h-1zM51 41h1v1h-1zM33 42h1v1h-1zM91 42h1v1h-1zM77 42h1v1h-1zM101 43h1v1h-1zM79 43h1v1h-1zM57 43h1v1h-1zM34 43h1v1h-1zM39 43h1v1h-1zM96 43h1v1h-1zM95 44h1v1h-1zM85 44h1v1h-1zM104 44h1v1h-1zM50 44h1v2h-1zM90 44h1v2h-1zM73 42h1v5h-1zM53 46h1v1h-1zM27 41h1v7h-1zM35 47h1v1h-1zM58 47h1v1h-1zM49 48h1v1h-1zM126 36h1v14h-1zM39 49h1v2h-1zM95 50h1v1h-1zM55 50h1v2h-1zM34 51h1v1h-1zM52 51h1v1h-1zM59 51h1v1h-1zM85 51h1v2h-1zM90 51h1v2h-1zM38 52h1v1h-1zM96 52h1v1h-1zM48 52h1v1h-1zM32 53h1v1h-1zM97 53h1v1h-1zM80 53h1v1h-1zM27 53h1v1h-1zM79 54h1v1h-1zM73 55h1v1h-1zM77 55h1v1h-1zM100 55h1v1h-1zM60 55h1v2h-1zM51 55h1v2h-1zM101 56h1v1h-1zM83 56h1v1h-1zM47 56h1v1h-1zM92 56h1v1h-1zM56 56h1v1h-1zM82 57h1v1h-1zM37 57h1v1h-1zM103 58h1v1h-1zM95 59h1v1h-1zM81 59h1v1h-1zM61 60h1v1h-1zM46 60h1v1h-1zM73 60h2v1h-2zM39 60h1v1h-1zM57 60h1v2h-1zM50 60h1v2h-1zM99 62h1v1h-1zM105 62h1v1h-1zM35 62h1v1h-1zM78 63h1v1h-1zM45 63h1v2h-1zM62 64h1v1h-1zM79 65h1v1h-1zM84 65h1v1h-1zM40 64h1v3h-1zM101 67h1v1h-1zM44 67h1v1h-1zM35 68h1v1h-1zM80 68h1v1h-1zM48 68h1v1h-1zM63 68h1v2h-1zM85 69h1v1h-1zM105 70h1v1h-1zM34 70h1v1h-1zM90 70h1v1h-1zM59 70h1v1h-1zM33 71h1v1h-1zM81 71h1v1h-1zM92 71h1v1h-1zM43 71h1v1h-1zM100 71h1v1h-1zM39 71h1v1h-1zM47 72h1v1h-1zM86 72h1v2h-1zM64 72h1v2h-1zM95 73h1v1h-1zM104 73h1v1h-1zM89 73h1v1h-1zM98 73h1v1h-1zM37 74h1v1h-1zM60 74h1v2h-1zM103 75h1v1h-1zM42 75h1v1h-1zM82 75h1v1h-1zM36 75h1v1h-1zM89 75h1v1h-1zM46 76h1v1h-1zM34 76h1v1h-1zM90 76h1v1h-1zM87 76h1v1h-1zM68 75h1v3h-1zM42 77h4v1h-4zM101 77h1v1h-1zM92 77h1v1h-1zM65 77h1v1h-1zM99 78h1v1h-1zM94 78h1v1h-1zM86 78h1v1h-1zM18 100h91v10h-91zM10 109h1v1h-1zM19 110h90v6h-90z'/><path fill='#515151' d='M108 11h1v1h-1zM19 11h1v1h-1zM116 20h1v1h-1zM10 20h1v1h-1zM33 36h1v1h-1zM79 37h1v1h-1zM56 37h1v1h-1zM100 37h1v1h-1zM96 37h1v1h-1zM51 40h1v1h-1zM29 41h3v1h-3zM57 42h1v1h-1zM75 42h2v1h-2zM39 42h1v1h-1zM85 43h1v1h-1zM34 44h1v1h-1zM102 44h1v1h-1zM80 45h1v1h-1zM54 46h1v1h-1zM58 46h1v1h-1zM53 47h1v1h-1zM49 47h1v1h-1zM59 50h1v1h-1zM48 51h1v1h-1zM27 48h1v5h-1zM55 52h1v1h-1zM52 52h1v1h-1zM33 52h1v1h-1zM85 53h1v1h-1zM90 53h1v1h-1zM73 47h1v8h-1zM37 54h1v1h-1zM60 54h1v1h-1zM91 55h1v1h-1zM47 55h1v1h-1zM84 55h1v1h-1zM74 55h3v1h-3zM36 55h1v2h-1zM56 57h1v1h-1zM81 58h1v1h-1zM38 58h1v1h-1zM104 59h1v1h-1zM46 59h1v1h-1zM32 59h1v1h-1zM61 59h1v1h-1zM82 60h1v1h-1zM96 60h1v1h-1zM76 61h1v1h-1zM105 61h1v1h-1zM27 59h1v4h-1zM83 62h1v1h-1zM73 62h1v1h-1zM40 63h1v1h-1zM62 63h1v1h-1zM100 64h1v1h-1zM79 66h1v1h-1zM44 66h1v1h-1zM35 63h1v5h-1zM63 67h1v1h-1zM58 67h1v1h-1zM40 67h1v2h-1zM85 68h1v1h-1zM80 69h1v1h-1zM48 69h1v1h-1zM91 70h1v1h-1zM43 70h1v1h-1zM59 71h1v1h-1zM105 71h1v1h-1zM81 72h1v1h-1zM94 72h1v1h-1zM99 72h1v1h-1zM89 72h1v1h-1zM96 73h2v1h-2zM47 73h1v1h-1zM38 73h1v1h-1zM68 60h1v15h-1zM42 74h1v1h-1zM104 74h1v1h-1zM22 61h1v16h-1zM82 76h1v1h-1zM65 76h1v1h-1zM60 76h1v1h-1zM100 78h1v1h-1zM87 78h1v1h-1zM83 78h3v1h-3zM116 92h1v1h-1zM10 93h9v7h-9zM10 100h8v9h-8zM11 109h7v1h-7z'/><path fill='#686868' d='M20 11h88v1h-88zM19 12h90v8h-90zM11 20h16v1h-16zM101 20h15v1h-15zM101 21h16v5h-16zM10 21h17v7h-17zM52 36h4v1h-4zM34 36h1v1h-1zM80 37h1v1h-1zM36 37h1v1h-1zM101 37h1v1h-1zM95 37h1v1h-1zM37 38h1v1h-1zM103 38h1v1h-1zM82 38h1v1h-1zM51 39h1v1h-1zM83 39h1v1h-1zM38 39h1v1h-1zM84 40h1v1h-1zM91 41h1v1h-1zM57 41h1v1h-1zM28 41h1v1h-1zM39 41h1v1h-1zM74 42h1v1h-1zM105 42h1v1h-1zM85 42h1v1h-1zM97 43h1v1h-1zM90 43h1v1h-1zM50 43h1v1h-1zM100 43h1v1h-1zM103 45h2v1h-2zM58 45h1v1h-1zM34 45h1v1h-1zM80 46h1v1h-1zM49 46h1v1h-1zM54 47h1v1h-1zM53 48h2v1h-2zM95 45h1v5h-1zM59 49h1v1h-1zM53 49h1v1h-1zM48 50h1v1h-1zM34 50h1v1h-1zM96 51h1v1h-1zM39 51h1v1h-1zM80 52h1v1h-1zM52 53h1v1h-1zM60 53h1v1h-1zM28 53h4v1h-4zM38 53h1v1h-1zM55 53h1v2h-1zM99 54h1v1h-1zM47 54h1v1h-1zM51 57h1v2h-1zM61 58h1v1h-1zM93 58h1v1h-1zM56 58h1v1h-1zM46 58h1v1h-1zM68 40h1v20h-1zM31 59h1v1h-1zM39 59h1v1h-1zM22 41h1v20h-1zM73 61h1v1h-1zM97 61h1v1h-1zM51 61h6v1h-6zM34 61h1v1h-1zM62 62h1v1h-1zM45 62h1v1h-1zM77 62h1v1h-1zM40 62h1v1h-1zM84 64h1v1h-1zM78 64h1v1h-1zM44 65h1v1h-1zM100 65h1v1h-1zM63 66h1v1h-1zM106 64h1v4h-1zM85 67h1v1h-1zM56 67h1v1h-1zM58 68h1v1h-1zM43 69h1v1h-1zM34 69h1v1h-1zM40 69h1v1h-1zM48 70h1v1h-1zM100 70h1v1h-1zM27 63h1v9h-1zM64 70h1v2h-1zM86 71h1v1h-1zM89 71h1v1h-1zM32 71h1v1h-1zM59 72h1v1h-1zM105 72h1v1h-1zM39 72h1v1h-1zM42 73h1v1h-1zM81 73h1v1h-1zM47 74h1v1h-1zM88 74h1v1h-1zM87 75h1v1h-1zM65 75h1v1h-1zM35 76h1v1h-1zM73 63h1v15h-1zM23 77h10v1h-10zM60 77h1v1h-1zM46 77h1v1h-1zM91 77h1v1h-1zM82 77h1v1h-1zM69 78h4v1h-4zM64 78h1v1h-1zM93 78h1v1h-1zM96 79h3v1h-3zM109 26h8v59h-8zM10 28h11v57h-11zM101 85h16v7h-16zM10 85h17v8h-17zM101 92h15v1h-15zM19 93h90v7h-90z'/><path fill='#808080' d='M27 20h74v6h-74zM27 26h82v2h-82zM21 28h88v8h-88zM56 36h53v1h-53zM35 36h17v1h-17zM102 37h7v1h-7zM81 37h14v1h-14zM37 37h15v1h-15zM38 38h14v1h-14zM104 38h5v1h-5zM83 38h11v1h-11zM57 37h12v3h-12zM105 39h4v1h-4zM84 39h9v1h-9zM21 36h2v5h-2zM39 39h12v2h-12zM57 40h11v1h-11zM85 40h7v1h-7zM85 41h6v1h-6zM106 40h3v3h-3zM40 41h11v2h-11zM28 42h5v1h-5zM86 42h5v1h-5zM74 43h5v1h-5zM98 43h2v1h-2zM58 41h10v4h-10zM96 44h6v1h-6zM40 43h10v3h-10zM105 43h4v3h-4zM28 43h6v3h-6zM96 45h7v1h-7zM74 44h6v3h-6zM59 45h9v4h-9zM28 46h7v4h-7zM40 46h9v4h-9zM54 49h1v1h-1zM96 46h13v5h-13zM74 47h7v5h-7zM28 50h6v2h-6zM40 50h8v2h-8zM60 49h8v4h-8zM97 51h12v2h-12zM28 52h5v1h-5zM86 43h4v11h-4zM53 50h2v4h-2zM39 52h9v2h-9zM74 52h6v2h-6zM98 53h11v1h-11zM52 54h3v1h-3zM74 54h5v1h-5zM100 54h9v1h-9zM38 54h9v1h-9zM85 54h6v2h-6zM101 55h8v1h-8zM37 55h10v2h-10zM102 56h7v1h-7zM84 56h8v1h-8zM61 53h7v5h-7zM83 57h10v1h-10zM38 57h9v1h-9zM103 57h6v1h-6zM52 55h4v4h-4zM82 58h11v1h-11zM39 58h7v1h-7zM104 58h5v1h-5zM28 59h3v1h-3zM82 59h13v1h-13zM105 59h4v2h-4zM51 59h6v2h-6zM83 60h13v1h-13zM62 58h6v4h-6zM40 59h6v3h-6zM28 60h6v2h-6zM83 61h14v1h-14zM74 61h2v1h-2zM74 62h3v1h-3zM84 62h15v1h-15zM106 61h3v3h-3zM84 63h16v1h-16zM41 62h4v3h-4zM74 63h4v2h-4zM63 62h5v4h-5zM85 64h15v2h-15zM74 65h5v2h-5zM85 66h16v1h-16zM107 64h2v4h-2zM49 67h7v1h-7zM57 67h1v1h-1zM28 62h7v7h-7zM41 65h3v4h-3zM49 68h9v1h-9zM64 66h4v4h-4zM86 67h15v3h-15zM74 67h6v3h-6zM41 69h2v1h-2zM49 69h10v2h-10zM28 69h6v2h-6zM92 70h8v1h-8zM86 70h4v1h-4zM28 71h4v1h-4zM93 71h7v1h-7zM106 68h3v5h-3zM40 70h3v3h-3zM48 71h11v2h-11zM95 72h4v1h-4zM74 70h7v4h-7zM87 71h2v3h-2zM39 73h3v1h-3zM65 70h3v5h-3zM105 73h4v2h-4zM48 73h12v2h-12zM87 74h1v1h-1zM38 74h4v1h-4zM37 75h5v1h-5zM104 75h5v1h-5zM88 75h1v1h-1zM21 41h1v36h-1zM36 76h6v1h-6zM103 76h6v1h-6zM88 76h2v1h-2zM74 74h8v4h-8zM47 75h13v3h-13zM66 75h2v3h-2zM21 77h2v1h-2zM102 77h7v1h-7zM88 77h3v1h-3zM33 77h9v1h-9zM88 78h5v1h-5zM101 78h8v1h-8zM21 78h43v1h-43zM73 78h10v1h-10zM65 78h4v1h-4zM99 79h10v1h-10zM21 79h75v1h-75zM21 80h88v5h-88zM27 85h74v8h-74z'/>)";

constexpr const char *ModuleId = "cinematic_mode.main";
constexpr const char *BarsButtonId = "cinematic_mode.bars";
constexpr const char *UiButtonId = "cinematic_mode.ui";
std::atomic<bool> running{false};
std::atomic<bool> moduleOn{true};
std::atomic<bool> barsShown{true};
std::atomic<int> barSize{120};
std::atomic<int> opacity{100};
std::atomic<std::uint32_t> rgb{0};

std::string modName;
std::string barsText = "BARS";
std::string uiText = "UI";
bool barsBlocky = true;
bool uiBlocky = true;
int buttonOpacity = 100;

std::uint32_t parseColor(std::string s) {
    const bool hex = s.find_first_of("#xXabcdefABCDEF") != std::string::npos;
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    const long long v = std::strtoll(s.c_str(), nullptr, hex ? 16 : 10);
    return static_cast<std::uint32_t>(v) & 0x00FFFFFFu;
}

void draw() {
    std::vector<pl::modmenu::DrawCommand> commands;
    if (moduleOn && barsShown) {
        const auto screen = pl::modmenu::getHudSurfaceSize();
        const float width = screen.width > 0 ? screen.width : 2400.0f;
        const float height = screen.height > 0 ? screen.height : 1080.0f;
        const float h = static_cast<float>(barSize.load());
        const auto alpha = static_cast<std::uint32_t>(opacity.load() * 255 / 100);
        for (float y : {0.0f, height - h}) {
            pl::modmenu::DrawCommand bar;
            bar.type = pl::modmenu::DrawCommandType::RectFilled;
            bar.y = y;
            bar.w = width;
            bar.h = h;
            bar.color = (alpha << 24) | rgb.load();
            commands.push_back(bar);
        }
    }
    pl::modmenu::submitDrawCommands(ModuleId, commands);
}

// art == nullptr means a plain text button (used for custom text)
void makeButton(const char *id, const char *name, const std::string &text,
                const char *art, int keyCode, bool togglesBars) {
    const auto alpha = static_cast<std::uint32_t>(buttonOpacity * 255 / 100) << 24;
    pl::modmenu::unregisterButton(id);
    pl::modmenu::ButtonBuilder button(id, name);
    button.modId(modName)
        .moduleId(ModuleId)
        .label(text)
        .androidKeyCode(keyCode)
        .behavior(pl::modmenu::ButtonBehavior::Click);
    if (art) {
        const std::string fade = std::to_string(buttonOpacity / 100.0f);
        button.svgIcon("<svg xmlns='http://www.w3.org/2000/svg' width='128' height='128' "
                       "viewBox='0 0 128 128'><g opacity='" + fade + "'>" + art +
                       "</g></svg>")
            .styleColors(0x01000000u, 0x01000000u, 0x01000000u);
    } else {
        button.styleColors(alpha | 0x808080u, alpha | 0x686868u, alpha | 0x000000u)
            .textColor(alpha | 0x111111u)
            .activeTextColor(alpha | 0xFFFFFFu);
    }
    if (togglesBars) {
        button.onEvent([](auto, pl::modmenu::ButtonEvent event, float) {
            if (event == pl::modmenu::ButtonEvent::Click) {
                barsShown = !barsShown;
                draw();
            }
        });
    }
    button.registerButton();
}

void makeButtons() {
    const char *barsArt = barsText == "BARS" ? (barsBlocky ? kBarsBlocky : kBarsSans) : nullptr;
    const char *uiArt = uiText == "UI" ? (uiBlocky ? kUiBlocky : kUiSans) : nullptr;
    makeButton(BarsButtonId, "Cinematic Bars", barsText, barsArt, 0, true);
    makeButton(UiButtonId, "Hide UI", uiText, uiArt, 131, false);
}

void onSetting(std::string_view key, const std::string &value) {
    const bool on = value == "true" || value == "1";
    if (key == "barSize") barSize = std::atoi(value.c_str());
    if (key == "opacity") opacity = std::atoi(value.c_str());
    if (key == "color") rgb = parseColor(value);
    if (key == "barsText") { barsText = value; makeButtons(); }
    if (key == "uiText") { uiText = value; makeButtons(); }
    if (key == "barsBlocky") { barsBlocky = on; makeButtons(); }
    if (key == "uiBlocky") { uiBlocky = on; makeButtons(); }
    if (key == "buttonOpacity") {
        buttonOpacity = std::atoi(value.c_str());
        makeButtons();
    }
    if (key == "reset") {
        barSize = 120;
        opacity = 100;
        rgb = 0;
        barsShown = true;
        barsText = "BARS";
        uiText = "UI";
        barsBlocky = true;
        uiBlocky = true;
        buttonOpacity = 100;
        makeButtons();
    }
    draw();
}
}

ClangeMeMod &ClangeMeMod::instance() {
    static ClangeMeMod instance;
    return instance;
}

ClangeMeMod::ClangeMeMod() : mSelf(*ll::mod::NativeMod::current()) {}

bool ClangeMeMod::load() {
    auto &self = getSelf();
    std::error_code ec;
    std::filesystem::create_directories(self.getDataDir(), ec);
    if (ec) return false;
    std::filesystem::create_directories(self.getConfigDir(), ec);
    if (ec) return false;
    mConfigFile.emplace();
    if (!mConfigFile->load()) return false;
    mConfig = mConfigFile->value();
    return true;
}

bool ClangeMeMod::enable() {
    using pl::modmenu::ConfigType;
    moduleOn = mConfig.enabled;
    modName = getSelf().getId();
    pl::modmenu::ModuleBuilder(ModuleId, "Cinematic Mode")
        .modId(modName)
        .description("Cinematic photo mode")
        .defaultEnabled(moduleOn)
        .onToggle([](auto, bool on) {
            moduleOn = on;
            draw();
        })
        .config("barSize", "Bar Size", ConfigType::SliderInt, "120", "0", "400")
        .config("opacity", "Bar Opacity %", ConfigType::SliderInt, "100", "0", "100")
        .config("color", "Bar Colour", ConfigType::Color, "#000000")
        .config("barsBlocky", "Bars Font: Blocky (off = Sans)", ConfigType::Toggle, "true")
        .config("uiBlocky", "UI Font: Blocky (off = Sans)", ConfigType::Toggle, "true")
        .config("barsText", "BARS Button Text", ConfigType::Text, "BARS")
        .config("uiText", "UI Button Text", ConfigType::Text, "UI")
        .config("buttonOpacity", "Button Opacity %", ConfigType::SliderInt,
                "100", "10", "100")
        .config("reset", "Reset Settings", ConfigType::Button)
        .onConfigChanged([](auto, auto key, auto value) {
            onSetting(key, std::string(value));
        })
        .registerModule();

    makeButtons();

    running = true;
    std::thread([] {
        while (running) {
            draw();
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    }).detach();
    return true;
}

bool ClangeMeMod::disable() {
    running = false;
    pl::modmenu::unregisterButton(BarsButtonId);
    pl::modmenu::unregisterButton(UiButtonId);
    pl::modmenu::unregisterModule(ModuleId);
    return true;
}

bool ClangeMeMod::unload() {
    mConfigFile.reset();
    return true;
}

} // namespace clange_me
