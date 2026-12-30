/*
 * ============================================================================
 * TUGAS AKHIR GRAFIK KOMPUTER - MINIATUR INTERIOR TOKO BELIKOPI (LANTAI 1)
 * ============================================================================
 * PEMBAGIAN TUGAS TIM:
 *   1. DADANG : Ruangan (lantai, tiang tulangan, dinding, plafon, neon),
 *               pencahayaan & lampu plafon, serta rolling door sliding.
 *   2. NESYA  : Kursi & meja pengunjung (bundar, stool, kotak besar, cafe,
 *               bangku balok), orang/pengunjung duduk, dan kipas angin dinding.
 *   3. RIPA   : Full isi ruang kasir (dinding kasir, pintu geser putih,
 *               jendela kaca, meja L, laptop, box donat + donat 3D, botol,
 *               gelas kopi, kursi kasir, mesin kopi, barista, bunga & ember).
 *
 * CATATAN OBJEK UNIK (TIDAK DUPLIKAT):
 *   Setiap jenis objek hanya dibuat 1 kali sebagai fungsi modular lalu
 *   dipanggil ulang dengan posisi berbeda (transformasi glTranslatef).
 *
 * LIBRARY & ASET EKSTERNAL YANG DIGUNAKAN:
 *   1. <GL/glut.h>    : OpenGL klasik / FreeGLUT (bawaan praktikum).
 *   2. stb_image.h    : Library 1-file header untuk membaca gambar PNG tekstur.
 *   3. assets/tekstur : Gambar PNG (keramik, dinding, rolling door, logo, POS).
 *   4. assets/model   : Model 3D .OBJ + .MTL (barista, mesin kopi, bunga, orang).
 *
 * PENJELASAN KODE BARU (DI LUAR PERTEMUAN 1-11):
 *   - std::vector / std::map : Wadah daftar dinamis (mirip array yang otomatis
 *     menyesuaikan ukuran) untuk menyimpan vertex OBJ, perabot, & objek kasir.
 *   - gluCylinder / gluDisk  : Fungsi bawaan GLU untuk menggambar silinder &
 *     tutup lingkarannya (dipakai untuk tiang, botol, gelas, kipas, pot).
 *   - gluBuild2DMipmaps      : Membuat versi tekstur bertingkat agar garis
 *     miring tidak terlihat patah-patah (bergerigi).
 *   - GLUT_MULTISAMPLE       : Anti-aliasing bawaan GLUT untuk menghaluskan tepi.
 *   - GL_BLEND / ALPHA_TEST  : Agar kaca jendela tembus pandang dan teks PNG
 *     menempel di tembok tanpa kotak latar belakang.
 *   - cekTabrakan...()       : Cek jarak/kotak (AABB) sederhana agar objek
 *     berhenti otomatis ketika bersentuhan (tidak saling menembus).
 *
 * Semua kontrol menggunakan KEYBOARD (panduan dicetak di Console Terminal).
 * ============================================================================
 */

#include <GL/glut.h>
#include <cmath>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>

// Konstanta multisample (anti-aliasing) agar garis miring halus dan tidak patah-patah
#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

using namespace std;

const float PI = 3.14159265f;

// ============================================================================
// STRUKTUR DATA UNTUK MODEL 3D (.OBJ) DAN PERABOT INTERAKTIF
// ============================================================================

struct Titik3D {
    float x, y, z;
};

struct WarnaRGB {
    float r, g, b;
};

struct SegitigaOBJ {
    int v[3];
    int vn[3];
    WarnaRGB warna;
};

struct ModelOBJ {
    vector<Titik3D> posisiVertex;
    vector<Titik3D> vektorNormal;
    vector<SegitigaOBJ> daftarSegitiga;
    bool berhasilDimuat;
};

// Jenis perabot pengunjung yang bisa digeser & diputar
enum JenisPerabot {
    MEJA_BUNDAR_HITAM,
    KURSI_STOOL_HITAM,
    MEJA_KOTAK_BESAR,
    KURSI_CAFE_HITAM
};

struct Perabot {
    string nama;
    JenisPerabot jenis;
    float x, z;
    float rotasiY;
    float radiusTabrak;
};

// ============================================================================
// VARIABEL GLOBAL (KAMERA, ANIMASI, LAMPU, KIPAS, PINTU, BUNGA, PERABOT)
// ============================================================================

// --- Kamera 2 POV ---
int modeKamera = 1; // 1 = Luar sudut kiri atas (default), 2 = POV manusia di dalam
// Parameter POV 1 (Orbit dari luar sudut kiri atas)
float sudutOrbitY = -42.0f;
float sudutOrbitX = 32.0f;
float jarakKamera = 13.5f;
float targetX = 0.0f, targetY = 1.2f, targetZ = 0.2f;
// Parameter POV 2 (Manusia berjalan di dalam toko)
float posisiManusiaX = 0.9f;
float posisiManusiaY = 1.60f;
float posisiManusiaZ = 4.6f;
float arahLihatY = 180.0f; // 180 derajat menghadap ke -Z (dalam toko)
float arahLihatX = 0.0f;

// Posisi kamera aktual (dihitung tiap frame untuk cek transparansi dinding/atap)
float posisiKameraAktualX = -7.0f;
float posisiKameraAktualY = 7.0f;
float posisiKameraAktualZ = 9.0f;

// --- Lampu (nyala/mati bersamaan) ---
bool lampuNyala = true;

// --- Kipas Angin Dinding (3 unit, inersia pelan sampai berhenti + tengok kiri-kanan) ---
bool kipasNyala = true;
float sudutBalingKipas = 0.0f;
float kecepatanKipas = 18.0f;      // derajat per frame
const float KECEPATAN_KIPAS_MAKS = 18.0f;
float faseTengokKipas = 0.0f;      // fase sudut untuk gerakan kipas tengok kiri & kanan

// --- Rolling Door Depan ---
bool rollingDoorTerbuka = true;
float bukaanRollingDoor = 1.0f;    // 1.0 = terbuka penuh ke atas, 0.0 = tertutup penuh

// --- Pintu Geser Ruang Kasir (mepet dinding kiri) ---
bool pintuKasirTerbuka = false;
float bukaanPintuKasir = 0.0f;     // 0.0 = tertutup, 1.0 = terbuka geser ke kanan

// --- Box Donat di dalam Ruang Kasir ---
bool boxDonatTerbuka = false;
float sudutTutupDonat = 0.0f;      // 0..105 derajat

// --- Bunga di Depan Kasir & Ember Siram ---
float skalaBunga = 0.55f;          // mulai kecil
const float SKALA_BUNGA_MIN = 0.55f;
const float SKALA_BUNGA_MAKS = 1.35f; // batas maksimal yang masuk akal
bool sedangMenyiram = false;
float waktuSiram = 0.0f;           // 0.0 .. 1.0 siklus animasi siram

// --- Perabot Pengunjung yang Bisa Dipilih & Digerakkan ---
vector<Perabot> daftarPerabot;
int indeksPilihan = 0;
float sudutIndikator = 0.0f;

// --- Mode Pilihan Objek: 0 = Luar (Meja & Kursi), 1 = Dalam Kasir (Botol, Box Donat, Minuman) ---
int modePilihan = 0;

struct ObjekKasir {
    string nama;
    int jenis; // 0 = botol sirup, 1 = gelas kopi, 2 = box donat, 3 = laptop kasir, 4 = kursi kasir
    float x, y, z;
    float rotasiY;
    float r, g, b;
    float radiusIndikator;
};
vector<ObjekKasir> daftarObjekKasir;
int indeksKasir = 0;

// --- ID Tekstur OpenGL ---
GLuint texLantaiKeramik = 0;
GLuint texKeramikKasir = 0;
GLuint texDindingHashtag = 0;
GLuint texDindingKiriBelikopi = 0;
GLuint texDindingBelakang = 0;
GLuint texSignBelikopi = 0;
GLuint texKayuTerang = 0;
GLuint texKayuGelap = 0;
GLuint texRollingDoor = 0;
GLuint texPintuKasirPutih = 0;
GLuint texLayarPOS = 0;
GLuint texStikerPesan = 0;
GLuint texStikerAmbil = 0;
GLuint texNeonBelikopi = 0;

// --- Model 3D dari File .OBJ ---
ModelOBJ modelBarista;
ModelOBJ modelMesinKopi;
ModelOBJ modelBunga;
ModelOBJ modelPengunjung1;
ModelOBJ modelPengunjung2;

// Quadric GLU untuk silinder & lingkaran
GLUquadric* quadSilinder = NULL;

// ============================================================================
// FUNGSI PEMUAT TEKSTUR (MENGGUNAKAN LIBRARY stb_image.h)
// ============================================================================

// [DIBUAT OLEH: BERSAMA / UTILITAS TIM] Memuat gambar tekstur PNG menggunakan stb_image.h
GLuint muatTekstur(const char* namaFile) {
    int lebar, tinggi, kanal;
    stbi_set_flip_vertically_on_load(1);
    unsigned char* dataGambar = stbi_load(namaFile, &lebar, &tinggi, &kanal, 0);
    if (!dataGambar) {
        cout << "[PERINGATAN] Gagal memuat tekstur: " << namaFile << endl;
        return 0;
    }

    GLuint idTekstur;
    glGenTextures(1, &idTekstur);
    glBindTexture(GL_TEXTURE_2D, idTekstur);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    // Pakai mipmap trilinear agar garis tekstur miring terlihat halus dan tidak patah-patah
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    GLenum format = (kanal == 4) ? GL_RGBA : GL_RGB;
    gluBuild2DMipmaps(GL_TEXTURE_2D, format, lebar, tinggi, format, GL_UNSIGNED_BYTE, dataGambar);

    stbi_image_free(dataGambar);
    return idTekstur;
}

// ============================================================================
// FUNGSI PEMUAT & PENGGAMBAR MODEL 3D (.OBJ + .MTL)
// ============================================================================

// [DIBUAT OLEH: BERSAMA / UTILITAS TIM] Membaca file .mtl untuk mendapatkan warna (Kd) tiap material
map<string, WarnaRGB> muatMaterialMTL(const string& jalurMTL) {
    map<string, WarnaRGB> daftarWarna;
    ifstream file(jalurMTL.c_str());
    if (!file.is_open()) return daftarWarna;

    string baris, namaMat;
    while (getline(file, baris)) {
        stringstream ss(baris);
        string kata;
        ss >> kata;
        if (kata == "newmtl") {
            ss >> namaMat;
        } else if (kata == "Kd" && !namaMat.empty()) {
            WarnaRGB w;
            ss >> w.r >> w.g >> w.b;
            daftarWarna[namaMat] = w;
        }
    }
    return daftarWarna;
}

// [DIBUAT OLEH: BERSAMA / UTILITAS TIM] Membaca file .obj (format v, vn, usemtl, f v//vn)
ModelOBJ muatModelOBJ(const string& jalurOBJ, const string& jalurMTL) {
    ModelOBJ model;
    model.berhasilDimuat = false;

    map<string, WarnaRGB> kamusWarna = muatMaterialMTL(jalurMTL);
    WarnaRGB warnaAktif = { 0.8f, 0.8f, 0.8f };

    ifstream file(jalurOBJ.c_str());
    if (!file.is_open()) {
        cout << "[PERINGATAN] Gagal memuat model OBJ: " << jalurOBJ << endl;
        return model;
    }

    string baris;
    while (getline(file, baris)) {
        stringstream ss(baris);
        string jenis;
        ss >> jenis;

        if (jenis == "v") {
            Titik3D t;
            ss >> t.x >> t.y >> t.z;
            model.posisiVertex.push_back(t);
        } else if (jenis == "vn") {
            Titik3D n;
            ss >> n.x >> n.y >> n.z;
            model.vektorNormal.push_back(n);
        } else if (jenis == "usemtl") {
            string namaMat;
            ss >> namaMat;
            if (kamusWarna.count(namaMat)) {
                warnaAktif = kamusWarna[namaMat];
            }
        } else if (jenis == "f") {
            SegitigaOBJ s;
            s.warna = warnaAktif;
            bool valid = true;
            for (int i = 0; i < 3; i++) {
                string token;
                if (!(ss >> token)) { valid = false; break; }
                size_t posGaris = token.find("//");
                if (posGaris != string::npos) {
                    s.v[i] = atoi(token.substr(0, posGaris).c_str()) - 1;
                    s.vn[i] = atoi(token.substr(posGaris + 2).c_str()) - 1;
                } else {
                    s.v[i] = atoi(token.c_str()) - 1;
                    s.vn[i] = -1;
                }
            }
            if (valid) model.daftarSegitiga.push_back(s);
        }
    }
    model.berhasilDimuat = !model.daftarSegitiga.empty();
    return model;
}

// [DIBUAT OLEH: BERSAMA / UTILITAS TIM] Menggambar model .obj yang sudah dimuat
void gambarModelOBJ(const ModelOBJ& model) {
    if (!model.berhasilDimuat) return;
    glBegin(GL_TRIANGLES);
    for (size_t i = 0; i < model.daftarSegitiga.size(); i++) {
        const SegitigaOBJ& s = model.daftarSegitiga[i];
        glColor3f(s.warna.r, s.warna.g, s.warna.b);
        for (int k = 0; k < 3; k++) {
            if (s.vn[k] >= 0 && s.vn[k] < (int)model.vektorNormal.size()) {
                const Titik3D& n = model.vektorNormal[s.vn[k]];
                glNormal3f(n.x, n.y, n.z);
            }
            if (s.v[k] >= 0 && s.v[k] < (int)model.posisiVertex.size()) {
                const Titik3D& v = model.posisiVertex[s.v[k]];
                glVertex3f(v.x, v.y, v.z);
            }
        }
    }
    glEnd();
}

// ============================================================================
// FUNGSI PRIMITIF DASAR (DIPAKAI ULANG UNTUK MENYUSUN SEMUA OBJEK)
// ============================================================================

// [DIBUAT OLEH: BERSAMA / UTILITAS TIM] Mengatur tingkat kilau material (specular & shininess)
void aturKilauMaterial(float kilau, float kehalusan) {
    GLfloat spekular[] = { kilau, kilau, kilau, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spekular);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, kehalusan);
}

// [DIBUAT OLEH: BERSAMA / UTILITAS TIM] Mengatur cahaya emisi (benda yang menyala sendiri)
void aturEmisiMaterial(float r, float g, float b) {
    GLfloat emisi[] = { r, g, b, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emisi);
}

// [DIBUAT OLEH: BERSAMA / UTILITAS TIM] Menggambar balok warna polos (dari glutSolidCube yang diskala)
void gambarBalok(float lebar, float tinggi, float tebal, float r, float g, float b, float alpha = 1.0f) {
    glColor4f(r, g, b, alpha);
    glPushMatrix();
        glScalef(lebar, tinggi, tebal);
        glutSolidCube(1.0f);
    glPopMatrix();
}

// [DIBUAT OLEH: BERSAMA / UTILITAS TIM] Menggambar balok dengan tekstur di semua sisinya
void gambarBalokTekstur(float lebar, float tinggi, float tebal, GLuint idTekstur,
                        float ulangU = 1.0f, float ulangV = 1.0f, float alpha = 1.0f) {
    float hx = lebar * 0.5f;
    float hy = tinggi * 0.5f;
    float hz = tebal * 0.5f;

    if (idTekstur != 0) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, idTekstur);
    }
    glColor4f(1.0f, 1.0f, 1.0f, alpha);

    glBegin(GL_QUADS);
        // Depan (+Z)
        glNormal3f(0.0f, 0.0f, 1.0f);
        glTexCoord2f(0.0f, 0.0f);     glVertex3f(-hx, -hy,  hz);
        glTexCoord2f(ulangU, 0.0f);   glVertex3f( hx, -hy,  hz);
        glTexCoord2f(ulangU, ulangV); glVertex3f( hx,  hy,  hz);
        glTexCoord2f(0.0f, ulangV);   glVertex3f(-hx,  hy,  hz);

        // Belakang (-Z)
        glNormal3f(0.0f, 0.0f, -1.0f);
        glTexCoord2f(0.0f, 0.0f);     glVertex3f( hx, -hy, -hz);
        glTexCoord2f(ulangU, 0.0f);   glVertex3f(-hx, -hy, -hz);
        glTexCoord2f(ulangU, ulangV); glVertex3f(-hx,  hy, -hz);
        glTexCoord2f(0.0f, ulangV);   glVertex3f( hx,  hy, -hz);

        // Kanan (+X)
        glNormal3f(1.0f, 0.0f, 0.0f);
        glTexCoord2f(0.0f, 0.0f);     glVertex3f( hx, -hy,  hz);
        glTexCoord2f(ulangU, 0.0f);   glVertex3f( hx, -hy, -hz);
        glTexCoord2f(ulangU, ulangV); glVertex3f( hx,  hy, -hz);
        glTexCoord2f(0.0f, ulangV);   glVertex3f( hx,  hy,  hz);

        // Kiri (-X)
        glNormal3f(-1.0f, 0.0f, 0.0f);
        glTexCoord2f(0.0f, 0.0f);     glVertex3f(-hx, -hy, -hz);
        glTexCoord2f(ulangU, 0.0f);   glVertex3f(-hx, -hy,  hz);
        glTexCoord2f(ulangU, ulangV); glVertex3f(-hx,  hy,  hz);
        glTexCoord2f(0.0f, ulangV);   glVertex3f(-hx,  hy, -hz);

        // Atas (+Y)
        glNormal3f(0.0f, 1.0f, 0.0f);
        glTexCoord2f(0.0f, 0.0f);     glVertex3f(-hx,  hy,  hz);
        glTexCoord2f(ulangU, 0.0f);   glVertex3f( hx,  hy,  hz);
        glTexCoord2f(ulangU, ulangV); glVertex3f( hx,  hy, -hz);
        glTexCoord2f(0.0f, ulangV);   glVertex3f(-hx,  hy, -hz);

        // Bawah (-Y)
        glNormal3f(0.0f, -1.0f, 0.0f);
        glTexCoord2f(0.0f, 0.0f);     glVertex3f(-hx, -hy, -hz);
        glTexCoord2f(ulangU, 0.0f);   glVertex3f( hx, -hy, -hz);
        glTexCoord2f(ulangU, ulangV); glVertex3f( hx, -hy,  hz);
        glTexCoord2f(0.0f, ulangV);   glVertex3f(-hx, -hy,  hz);
    glEnd();

    if (idTekstur != 0) {
        glDisable(GL_TEXTURE_2D);
    }
}

// [DIBUAT OLEH: BERSAMA / UTILITAS TIM] Menggambar silinder tegak ke atas sepanjang sumbu Y
void gambarSilinderTegak(float radiusBawah, float radiusAtas, float tinggi,
                         int segmen, float r, float g, float b, bool tutupAtas = true, bool tutupBawah = true) {
    glColor3f(r, g, b);
    glPushMatrix();
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f); // arahkan sumbu Z GLU ke sumbu +Y
        gluCylinder(quadSilinder, radiusBawah, radiusAtas, tinggi, segmen, 1);
        if (tutupBawah) {
            glPushMatrix();
                glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
                gluDisk(quadSilinder, 0.0, radiusBawah, segmen, 1);
            glPopMatrix();
        }
        if (tutupAtas) {
            glPushMatrix();
                glTranslatef(0.0f, 0.0f, tinggi);
                gluDisk(quadSilinder, 0.0, radiusAtas, segmen, 1);
            glPopMatrix();
        }
    glPopMatrix();
}

// ============================================================================
// PENCAHAYAAN REALISTIS (MULTI-LAMPU WARM WHITE + ATENUASI + SPECULAR)
// ============================================================================

// [DIBUAT OLEH: DADANG] Mengatur pencahayaan ruangan & 6 titik sumber lampu
void aturPencahayaanRealistis() {
    glEnable(GL_LIGHTING);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);

    if (lampuNyala) {
        // Pencahayaan ruangan putih-abu bersih & terang (dikembalikan seperti semula)
        GLfloat ambientGlobal[] = { 0.27f, 0.28f, 0.30f, 1.0f };
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambientGlobal);
    } else {
        // Suasana gelap natural ketika seluruh lampu dimatikan
        GLfloat ambientGelap[] = { 0.06f, 0.06f, 0.08f, 1.0f };
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambientGelap);
    }

    // 6 titik sumber cahaya realistis tersebar di plafon & ruang kasir
    GLfloat posisiLampu[6][4] = {
        { -1.35f, 3.45f,  3.8f, 1.0f }, // Depan kiri (atas area kasir)
        {  1.35f, 3.45f,  3.8f, 1.0f }, // Depan kanan
        { -1.35f, 3.45f,  0.0f, 1.0f }, // Tengah kiri
        {  1.35f, 3.45f,  0.0f, 1.0f }, // Tengah kanan
        {  0.00f, 3.45f, -4.2f, 1.0f }, // Belakang (dekat neon belikopi)
        { -1.75f, 2.55f,  3.8f, 1.0f }  // Dalam ruang kasir
    };

    GLfloat warnaDifus[4]    = { 0.64f, 0.66f, 0.69f, 1.0f }; // Putih netral bersih
    GLfloat warnaAmbient[4]  = { 0.04f, 0.04f, 0.05f, 1.0f };
    GLfloat warnaSpekular[4] = { 0.62f, 0.64f, 0.68f, 1.0f };

    GLenum idLampu[6] = { GL_LIGHT0, GL_LIGHT1, GL_LIGHT2, GL_LIGHT3, GL_LIGHT4, GL_LIGHT5 };

    for (int i = 0; i < 6; i++) {
        if (lampuNyala) {
            glEnable(idLampu[i]);
            glLightfv(idLampu[i], GL_POSITION, posisiLampu[i]);
            glLightfv(idLampu[i], GL_AMBIENT, warnaAmbient);
            glLightfv(idLampu[i], GL_DIFFUSE, warnaDifus);
            glLightfv(idLampu[i], GL_SPECULAR, warnaSpekular);
            // Atenuasi jarak agar cahaya jatuh bertahap dan realistis
            glLightf(idLampu[i], GL_CONSTANT_ATTENUATION, 0.85f);
            glLightf(idLampu[i], GL_LINEAR_ATTENUATION, 0.14f);
            glLightf(idLampu[i], GL_QUADRATIC_ATTENUATION, 0.032f);
        } else {
            glDisable(idLampu[i]);
        }
    }
}

// [DIBUAT OLEH: DADANG] Menggambar 10 titik lampu downlight bulat di plafon (2 baris x 5 lampu)
void gambarSemuaLampuPlafon() {
    // Sembunyikan lampu plafon saat atap sedang transparan di POV 1 agar tidak melayang
    if (modeKamera == 1 && posisiKameraAktualY > 2.4f) return;

    float posisiX[2] = { -1.35f, 1.35f };
    float posisiZ[5] = { 4.2f, 2.0f, -0.2f, -2.4f, -4.6f };

    for (int ix = 0; ix < 2; ix++) {
        for (int iz = 0; iz < 5; iz++) {
            glPushMatrix();
                glTranslatef(posisiX[ix], 3.56f, posisiZ[iz]);
                // Ring bingkai putih downlight
                aturEmisiMaterial(0.0f, 0.0f, 0.0f);
                gambarSilinderTegak(0.16f, 0.16f, 0.03f, 22, 0.92f, 0.93f, 0.95f);
                // Bagian bohlam menyala putih bersih
                glTranslatef(0.0f, -0.01f, 0.0f);
                if (lampuNyala) {
                    aturEmisiMaterial(0.95f, 0.97f, 1.00f);
                    gambarSilinderTegak(0.12f, 0.12f, 0.02f, 20, 0.98f, 0.99f, 1.00f);
                } else {
                    aturEmisiMaterial(0.0f, 0.0f, 0.0f);
                    gambarSilinderTegak(0.12f, 0.12f, 0.02f, 20, 0.55f, 0.57f, 0.60f);
                }
                aturEmisiMaterial(0.0f, 0.0f, 0.0f);
            glPopMatrix();
        }
    }
}

// ============================================================================
// STRUKTUR BANGUNAN: LANTAI, TIANG TULANGAN, NEON, KIPAS, ROLLING DOOR, DINDING
// ============================================================================

// [DIBUAT OLEH: DADANG] Lantai keramik mengkilap (dibagi banyak petak agar pencahayaan smooth akurat)
void gambarLantai() {
    aturKilauMaterial(0.65f, 55.0f);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, texLantaiKeramik);
    glColor3f(1.0f, 1.0f, 1.0f);

    int jumlahX = 16;
    int jumlahZ = 30;
    float xAwal = -3.2f, xAkhir = 3.2f;
    float zAwal = -6.0f, zAkhir = 6.0f;
    float dx = (xAkhir - xAwal) / jumlahX;
    float dz = (zAkhir - zAwal) / jumlahZ;

    glNormal3f(0.0f, 1.0f, 0.0f);
    for (int ix = 0; ix < jumlahX; ix++) {
        for (int iz = 0; iz < jumlahZ; iz++) {
            float x0 = xAwal + ix * dx;
            float x1 = x0 + dx;
            float z0 = zAwal + iz * dz;
            float z1 = z0 + dz;
            float u0 = ix * 0.5f, u1 = (ix + 1) * 0.5f;
            float v0 = iz * 0.5f, v1 = (iz + 1) * 0.5f;

            glBegin(GL_QUADS);
                glTexCoord2f(u0, v0); glVertex3f(x0, 0.0f, z0);
                glTexCoord2f(u0, v1); glVertex3f(x0, 0.0f, z1);
                glTexCoord2f(u1, v1); glVertex3f(x1, 0.0f, z1);
                glTexCoord2f(u1, v0); glVertex3f(x1, 0.0f, z0);
            glEnd();
        }
    }
    glDisable(GL_TEXTURE_2D);

    // Keset hitam kecil di dekat pintu masuk
    aturKilauMaterial(0.05f, 5.0f);
    glPushMatrix();
        glTranslatef(0.95f, 0.01f, 5.55f);
        gambarBalok(1.1f, 0.02f, 0.65f, 0.14f, 0.14f, 0.15f);
    glPopMatrix();
}

// [DIBUAT OLEH: DADANG] 5 Tiang tulangan dinding di kanan & 5 tiang simetris di kiri (proporsional membagi 4 segmen ~2.9m)
void gambarSemuaTiangTulangan() {
    bool kiriTransparan  = (modeKamera == 1 && posisiKameraAktualX < -2.4f);
    bool kananTransparan = (modeKamera == 1 && posisiKameraAktualX >  2.4f);

    aturKilauMaterial(0.15f, 15.0f);
    float posisiZTiang[5] = { 5.82f, 2.95f, 0.10f, -3.05f, -5.82f };

    for (int i = 0; i < 5; i++) {
        // Tiang sisi kanan (+X) disembunyikan jika dinding kanan sedang menghalangi kamera POV 1
        if (!kananTransparan) {
            glPushMatrix();
                glTranslatef(3.09f, 1.80f, posisiZTiang[i]);
                gambarBalok(0.22f, 3.60f, 0.24f, 0.97f, 0.97f, 0.98f);
            glPopMatrix();
        }

        // Tiang sisi kiri (-X) disembunyikan jika dinding kiri sedang menghalangi kamera POV 1
        if (!kiriTransparan) {
            glPushMatrix();
                glTranslatef(-3.09f, 1.80f, posisiZTiang[i]);
                gambarBalok(0.22f, 3.60f, 0.24f, 0.97f, 0.97f, 0.98f);
            glPopMatrix();
        }
    }
}

// [DIBUAT OLEH: DADANG] Lampu neon merah-pink tulisan "belikopi." di tengah panel kisi-kisi dinding belakang
void gambarNeonBelikopi() {
    // Sembunyikan neon saat dinding belakang sedang disembunyikan di POV 1
    if (modeKamera == 1 && posisiKameraAktualZ < -5.2f) return;

    glPushMatrix();
        // Tengah bidang kisi-kisi abu-abu (x = -3.20..+2.05 -> pusat x = -0.575)
        glTranslatef(-0.575f, 1.85f, -5.93f);
        if (lampuNyala) {
            aturEmisiMaterial(0.55f, 0.16f, 0.22f);
        } else {
            aturEmisiMaterial(0.0f, 0.0f, 0.0f);
        }
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, texNeonBelikopi);
        if (lampuNyala) glColor3f(1.0f, 1.0f, 1.0f);
        else            glColor3f(0.45f, 0.46f, 0.48f);

        // Bidang 1-sisi menghadap ke dalam toko (+Z) dengan rasio proporsional 3.2 : 1
        glBegin(GL_QUADS);
            glNormal3f(0.0f, 0.0f, 1.0f);
            glTexCoord2f(0.0f, 0.0f); glVertex3f(-0.90f, -0.28f, 0.0f);
            glTexCoord2f(1.0f, 0.0f); glVertex3f( 0.90f, -0.28f, 0.0f);
            glTexCoord2f(1.0f, 1.0f); glVertex3f( 0.90f,  0.28f, 0.0f);
            glTexCoord2f(0.0f, 1.0f); glVertex3f(-0.90f,  0.28f, 0.0f);
        glEnd();
        glDisable(GL_TEXTURE_2D);
        aturEmisiMaterial(0.0f, 0.0f, 0.0f);
    glPopMatrix();
}

// [DIBUAT OLEH: NESYA] Menggambar 1 unit kipas angin tempel dinding BULAT TEBAL BERJARING + tiang nempel + tengok kiri-kanan
void gambarSatuKipasDinding(float x, float y, float z, float bedaFase) {
    aturKilauMaterial(0.55f, 45.0f);
    // Sudut tengok kiri-kanan (osilasi halus -42 derajat sampai +42 derajat)
    float sudutTengok = sin(faseTengokKipas + bedaFase) * 42.0f;

    glPushMatrix();
        glTranslatef(x, y, z);
        // Menempel di dinding kanan menghadap ke dalam ruangan (-X)
        glRotatef(-90.0f, 0.0f, 1.0f, 0.0f);

        // 1. Dudukan plat tempel dinding + TIANG PENYANGGA BESAR agar kokoh menempel di dinding
        gambarBalok(0.18f, 0.24f, 0.06f, 0.14f, 0.15f, 0.17f);
        // Tiang besi horizontal dari plat dinding ke engsel leher
        glPushMatrix();
            glTranslatef(0.0f, -0.02f, 0.03f);
            glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
            gambarSilinderTegak(0.026f, 0.024f, 0.15f, 14, 0.13f, 0.14f, 0.16f);
        glPopMatrix();
        // Tiang siku penyangga bawah agar terlihat kokoh tidak melayang
        glPushMatrix();
            glTranslatef(0.0f, -0.08f, 0.04f);
            glRotatef(62.0f, 1.0f, 0.0f, 0.0f);
            gambarSilinderTegak(0.018f, 0.018f, 0.14f, 12, 0.12f, 0.13f, 0.15f);
        glPopMatrix();
        // Engsel leher tempat kepala kipas menengok kiri & kanan
        glTranslatef(0.0f, 0.00f, 0.18f);
        glColor3f(0.16f, 0.17f, 0.19f);
        glutSolidSphere(0.048f, 16, 16);

        // --- BAGIAN KEPALA KIPAS BULAT TEBAL (MENENGOK KIRI - KANAN + MENUNDUK) ---
        glRotatef(sudutTengok, 0.0f, 1.0f, 0.0f);
        glRotatef(20.0f, 1.0f, 0.0f, 0.0f);

        // 2. Rumah motor dinamo belakang (bulat tebal)
        glPushMatrix();
            glTranslatef(0.0f, 0.0f, -0.03f);
            glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
            gambarSilinderTegak(0.115f, 0.105f, 0.16f, 22, 0.14f, 0.15f, 0.17f);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.0f, 0.0f, -0.03f);
            glScalef(1.0f, 1.0f, 0.85f);
            glColor3f(0.12f, 0.13f, 0.15f);
            glutSolidSphere(0.115f, 20, 16);
        glPopMatrix();

        // 3. Sangkar Kipas BULAT TEBAL BERJARING (bibir depan-belakang tebal + jaring kawat samping & depan tembus pandang)
        glTranslatef(0.0f, 0.0f, 0.16f);
        // Bibir depan & belakang bulat tebal + ring pengikat tengah
        glPushMatrix();
            glTranslatef(0.0f, 0.0f, 0.075f);
            glColor3f(0.18f, 0.19f, 0.22f);
            glutSolidTorus(0.015f, 0.298f, 12, 32);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.0f, 0.0f, 0.0f);
            glColor3f(0.16f, 0.17f, 0.20f);
            glutSolidTorus(0.009f, 0.305f, 10, 32);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.0f, 0.0f, -0.075f);
            glColor3f(0.14f, 0.15f, 0.17f);
            glutSolidTorus(0.015f, 0.298f, 12, 32);
        glPopMatrix();
        // Jaring kawat sisi samping (24 kawat keliling menghubungkan ring depan ke belakang agar tembus pandang!)
        for (int s = 0; s < 24; s++) {
            float sudutS = s * 15.0f;
            glPushMatrix();
                glRotatef(sudutS, 0.0f, 0.0f, 1.0f);
                glTranslatef(0.302f, 0.0f, 0.0f);
                gambarBalok(0.007f, 0.007f, 0.155f, 0.20f, 0.21f, 0.24f);
            glPopMatrix();
        }
        // Ring jaring konsentris depan & belakang
        glPushMatrix();
            glTranslatef(0.0f, 0.0f, 0.080f);
            glColor3f(0.20f, 0.21f, 0.24f);
            glutSolidTorus(0.007f, 0.21f, 8, 28);
            glutSolidTorus(0.007f, 0.13f, 8, 24);
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.0f, 0.0f, -0.080f);
            glColor3f(0.15f, 0.16f, 0.18f);
            glutSolidTorus(0.007f, 0.21f, 8, 28);
        glPopMatrix();
        // 8 jari-jari kawat pengaman depan & belakang
        for (int j = 0; j < 8; j++) {
            glPushMatrix();
                glRotatef(j * 22.5f, 0.0f, 0.0f, 1.0f);
                glPushMatrix();
                    glTranslatef(0.0f, 0.0f, 0.080f);
                    gambarBalok(0.58f, 0.007f, 0.007f, 0.20f, 0.21f, 0.24f);
                glPopMatrix();
                glPushMatrix();
                    glTranslatef(0.0f, 0.0f, -0.080f);
                    gambarBalok(0.58f, 0.007f, 0.007f, 0.15f, 0.16f, 0.18f);
                glPopMatrix();
            glPopMatrix();
        }
        // Tutup emblem bundar di tengah depan
        glPushMatrix();
            glTranslatef(0.0f, 0.0f, 0.078f);
            glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
            gambarSilinderTegak(0.068f, 0.062f, 0.018f, 22, 0.24f, 0.26f, 0.30f);
        glPopMatrix();

        // 4. Baling-Baling Kipas 3D Tebal & Lebar (berputar sesuai sudutBalingKipas)
        glPushMatrix();
            glRotatef(sudutBalingKipas, 0.0f, 0.0f, 1.0f);
            glPushMatrix();
                glScalef(1.0f, 1.0f, 0.80f);
                glColor3f(0.24f, 0.26f, 0.29f);
                glutSolidSphere(0.068f, 16, 16);
            glPopMatrix();
            for (int b = 0; b < 3; b++) {
                glPushMatrix();
                    glRotatef(b * 120.0f, 0.0f, 0.0f, 1.0f);
                    glRotatef(22.0f, 0.0f, 1.0f, 0.0f);
                    glPushMatrix();
                        glTranslatef(0.010f, 0.155f, 0.0f);
                        glScalef(0.095f, 0.125f, 0.022f);
                        glColor3f(0.20f, 0.22f, 0.25f);
                        glutSolidSphere(1.0f, 16, 12);
                    glPopMatrix();
                glPopMatrix();
            }
        glPopMatrix();
    glPopMatrix();
}

// [DIBUAT OLEH: NESYA] Menggambar ketiga kipas angin dinding di sepanjang dinding kanan (sejajar dekat tiang 2, 3, 4)
void gambarSemuaKipasAngin() {
    // Sembunyikan kipas saat dinding kanan sedang transparan di POV 1 agar tidak melayang
    if (modeKamera == 1 && posisiKameraAktualX > 2.4f) return;

    gambarSatuKipasDinding(3.04f, 2.72f,  2.95f, 0.0f);
    gambarSatuKipasDinding(3.04f, 2.72f,  0.10f, 1.1f);
    gambarSatuKipasDinding(3.04f, 2.72f, -3.05f, 2.2f);
}

// [DIBUAT OLEH: DADANG] Rolling door SLIDING kanan & kiri berupa 12 panel bilah persegi panjang (6 kiri + 6 kanan)
void gambarRollingDoorSliding(bool modeSolid, bool depanTransparan, bool kiriTransparan, bool kananTransparan) {
    aturKilauMaterial(0.55f, 45.0f);

    // 1. Rel lintasan L warna krem-netral serasi dengan rolling door krem
    if (depanTransparan != modeSolid) {
        float a = depanTransparan ? 0.25f : 1.0f;
        glPushMatrix(); glTranslatef(0.0f, 3.50f, 5.95f); gambarBalok(6.24f, 0.12f, 0.14f, 0.85f, 0.80f, 0.71f, a); glPopMatrix();
        glPushMatrix(); glTranslatef(0.0f, 0.015f, 5.95f); gambarBalok(6.24f, 0.03f, 0.09f, 0.70f, 0.65f, 0.56f, a); glPopMatrix();
    }
    if (kiriTransparan != modeSolid) {
        float a = kiriTransparan ? 0.20f : 1.0f;
        glPushMatrix(); glTranslatef(-3.04f, 3.50f, 4.30f); gambarBalok(0.12f, 0.10f, 3.30f, 0.85f, 0.80f, 0.71f, a); glPopMatrix();
        glPushMatrix(); glTranslatef(-3.04f, 0.015f, 4.30f); gambarBalok(0.09f, 0.03f, 3.30f, 0.70f, 0.65f, 0.56f, a); glPopMatrix();
    }
    if (kananTransparan != modeSolid) {
        float a = kananTransparan ? 0.20f : 1.0f;
        glPushMatrix(); glTranslatef(3.04f, 3.50f, 4.30f); gambarBalok(0.12f, 0.10f, 3.30f, 0.85f, 0.80f, 0.71f, a); glPopMatrix();
        glPushMatrix(); glTranslatef(3.04f, 0.015f, 4.30f); gambarBalok(0.09f, 0.03f, 3.30f, 0.70f, 0.65f, 0.56f, a); glPopMatrix();
    }

    // 2. 6 Panel Kiri + 6 Panel Kanan yang meluncur sliding mengikuti rel L
    const int jumlahPanelPerSisi = 6;
    const float batasDepan = 3.04f;
    const float lebarPanel = batasDepan / jumlahPanelPerSisi; // ~0.506 m per bilah panel
    const float tinggiPanel = 3.42f;
    const float jarakGeser = bukaanRollingDoor * 3.16f;

    for (int sisi = -1; sisi <= 1; sisi += 2) { // -1 = sisi kiri (belakang kasir), +1 = sisi kanan (belakang kursi bulat)
        for (int i = 0; i < jumlahPanelPerSisi; i++) {
            // Jarak sepanjang rel dari tengah depan (0.0) -> sudut (3.04) -> masuk ke samping dalam (>3.04)
            float s = (i + 0.5f) * lebarPanel + jarakGeser;
            bool diSamping = (s > batasDepan);

            bool panelTransparan = diSamping
                ? ((sisi < 0) ? kiriTransparan : kananTransparan)
                : depanTransparan;

            if (panelTransparan == modeSolid) continue;
            float alphaPanel = panelTransparan ? 0.22f : 1.0f;

            float px, pz, rotY;
            if (!diSamping) {
                // Masih di bagian depan toko
                px = sisi * s;
                pz = 5.95f;
                rotY = 0.0f;
            } else {
                // Sudah meluncur belok 90 derajat masuk menyusur dinding samping!
                // Kiri -> masuk ke belakang kasir (x = -3.04); Kanan -> masuk ke belakang kursi bulat (x = +3.04)
                px = sisi * batasDepan;
                pz = 5.95f - (s - batasDepan);
                rotY = (sisi > 0) ? 90.0f : -90.0f;
            }

            glPushMatrix();
                glTranslatef(px, tinggiPanel * 0.5f, pz);
                glRotatef(rotY, 0.0f, 1.0f, 0.0f);
                // Panel bilah-bilah persegi panjang dengan sedikit celah engsel antar panel
                gambarBalokTekstur(lebarPanel - 0.014f, tinggiPanel, 0.055f, texRollingDoor, 1.0f, 1.0f, alphaPanel);
            glPopMatrix();
        }
    }
}

// [DIBUAT OLEH: DADANG] Plafon / atap putih bersih (dibagi grid halus agar terang merata dan tetap putih, bukan abu)
void gambarPlafonPutih(float alphaAtap) {
    aturKilauMaterial(0.08f, 10.0f);
    if (lampuNyala) {
        // Pantulan cahaya ruangan lembut pada plafon agar selalu tampak putih bersih
        aturEmisiMaterial(0.28f, 0.29f, 0.30f);
    } else {
        aturEmisiMaterial(0.0f, 0.0f, 0.0f);
    }

    glColor4f(1.0f, 1.0f, 1.0f, alphaAtap);
    int gridX = 12;
    int gridZ = 24;
    float xAwal = -3.26f, xAkhir = 3.26f;
    float zAwal = -6.06f, zAkhir = 6.06f;
    float dx = (xAkhir - xAwal) / gridX;
    float dz = (zAkhir - zAwal) / gridZ;

    // Permukaan bawah plafon (terlihat dari dalam toko)
    glNormal3f(0.0f, -1.0f, 0.0f);
    for (int ix = 0; ix < gridX; ix++) {
        for (int iz = 0; iz < gridZ; iz++) {
            float x0 = xAwal + ix * dx;
            float x1 = x0 + dx;
            float z0 = zAwal + iz * dz;
            float z1 = z0 + dz;
            glBegin(GL_QUADS);
                glVertex3f(x0, 3.60f, z0);
                glVertex3f(x1, 3.60f, z0);
                glVertex3f(x1, 3.60f, z1);
                glVertex3f(x0, 3.60f, z1);
            glEnd();
        }
    }

    // Permukaan atas & sisi tipis atap
    glNormal3f(0.0f, 1.0f, 0.0f);
    glBegin(GL_QUADS);
        glVertex3f(xAwal, 3.68f, zAkhir);
        glVertex3f(xAkhir, 3.68f, zAkhir);
        glVertex3f(xAkhir, 3.68f, zAwal);
        glVertex3f(xAwal, 3.68f, zAwal);
    glEnd();

    aturEmisiMaterial(0.0f, 0.0f, 0.0f);
}

// [DIBUAT OLEH: DADANG] Menggambar dinding luar, teks dinding, rolling door, & plafon
// Di POV 1, sisi yang menghalangi kamera DISEMBUNYIKAN PENUH (tidak samar-samar)
void gambarDindingDanAtap(bool modeSolid) {
    if (!modeSolid) return; // Tidak perlu gambar versi transparan samar-samar

    aturKilauMaterial(0.12f, 12.0f);

    // Tentukan sisi mana yang menghalangi kamera saat di POV 1
    bool kiriTransparan     = (modeKamera == 1 && posisiKameraAktualX < -2.4f);
    bool kananTransparan    = (modeKamera == 1 && posisiKameraAktualX >  2.4f);
    bool belakangTransparan = (modeKamera == 1 && posisiKameraAktualZ < -5.2f);
    bool atapTransparan     = (modeKamera == 1 && posisiKameraAktualY >  2.4f);
    bool depanTransparan    = (modeKamera == 1 && posisiKameraAktualZ >  5.4f);

    if (!modeSolid) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
    }

    // 1. Dinding Belakang: Panel kisi-kisi abu-abu (kiri..tengah) + Pojok kanan tembok PUTIH polos sampai atas!
    if (belakangTransparan != modeSolid) {
        float a = belakangTransparan ? 0.22f : 1.0f;
        // Bidang kiri-tengah: panel kisi-kisi abu-abu (x = -3.20..+2.05, lebar 5.25m)
        glPushMatrix();
            glTranslatef(-0.575f, 1.80f, -6.02f);
            gambarBalokTekstur(5.25f, 3.60f, 0.14f, texDindingBelakang, 3.4f, 1.5f, a);
        glPopMatrix();
        // Bidang pojok kanan belakang: tembok PUTIH polos penuh setinggi lantai ke plafon (tanpa pintu)
        glPushMatrix();
            glTranslatef(2.625f, 1.80f, -6.02f);
            gambarBalok(1.15f, 3.60f, 0.14f, 0.98f, 0.98f, 0.99f, a);
        glPopMatrix();
    }

    // 2. Dinding Kiri (putih bersih + tulisan "belikopi." TANPA KOTAK sejajar simetris dengan dinding kanan)
    if (kiriTransparan != modeSolid) {
        float a = kiriTransparan ? 0.20f : 1.0f;
        glPushMatrix();
            glTranslatef(-3.22f, 1.80f, 0.0f);
            gambarBalok(0.14f, 3.60f, 12.04f, 0.97f, 0.97f, 0.98f, a);
        glPopMatrix();
        // Teks "belikopi." transparan (tanpa kotak latar) menempel di tembok kiri, sejajar simetris (z = -1.475)
        glPushMatrix();
            glTranslatef(-3.14f, 2.02f, -1.475f);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glEnable(GL_ALPHA_TEST);
            glAlphaFunc(GL_GREATER, 0.08f);
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, texDindingKiriBelikopi);
            glColor4f(1.0f, 1.0f, 1.0f, a);
            glBegin(GL_QUADS);
                glNormal3f(1.0f, 0.0f, 0.0f);
                glTexCoord2f(0.0f, 0.0f); glVertex3f(0.0f, -0.44f,  1.40f);
                glTexCoord2f(1.0f, 0.0f); glVertex3f(0.0f, -0.44f, -1.40f);
                glTexCoord2f(1.0f, 1.0f); glVertex3f(0.0f,  0.44f, -1.40f);
                glTexCoord2f(0.0f, 1.0f); glVertex3f(0.0f,  0.44f,  1.40f);
            glEnd();
            glDisable(GL_TEXTURE_2D);
            glDisable(GL_ALPHA_TEST);
            if (modeSolid) glDisable(GL_BLEND);
        glPopMatrix();
    }

    // 3. Dinding Kanan (putih bersih + tulisan "#belikopibarukamu" TANPA KOTAK pas di antara Tiang 3 & Tiang 4)
    if (kananTransparan != modeSolid) {
        float a = kananTransparan ? 0.20f : 1.0f;
        glPushMatrix();
            glTranslatef(3.22f, 1.80f, 0.0f);
            gambarBalok(0.14f, 3.60f, 12.04f, 0.97f, 0.97f, 0.98f, a);
        glPopMatrix();
        // Teks "#belikopibarukamu" transparan (tanpa kotak latar) menempel langsung di tembok kanan
        glPushMatrix();
            glTranslatef(3.14f, 2.02f, -1.475f);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glEnable(GL_ALPHA_TEST);
            glAlphaFunc(GL_GREATER, 0.08f);
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, texDindingHashtag);
            glColor4f(1.0f, 1.0f, 1.0f, a);
            glBegin(GL_QUADS);
                glNormal3f(-1.0f, 0.0f, 0.0f);
                glTexCoord2f(0.0f, 0.0f); glVertex3f(0.0f, -0.44f, -1.40f);
                glTexCoord2f(1.0f, 0.0f); glVertex3f(0.0f, -0.44f,  1.40f);
                glTexCoord2f(1.0f, 1.0f); glVertex3f(0.0f,  0.44f,  1.40f);
                glTexCoord2f(0.0f, 1.0f); glVertex3f(0.0f,  0.44f, -1.40f);
            glEnd();
            glDisable(GL_TEXTURE_2D);
            glDisable(GL_ALPHA_TEST);
            if (modeSolid) glDisable(GL_BLEND);
        glPopMatrix();
    }

    // 4. Rolling Door Depan (sliding kanan-kiri masuk belakang kasir & belakang kursi bulat)
    gambarRollingDoorSliding(modeSolid, depanTransparan, kiriTransparan, kananTransparan);

    // 5. Atap / Plafon Putih Bersih (lantai 1)
    if (atapTransparan != modeSolid) {
        float a = atapTransparan ? 0.16f : 1.0f;
        gambarPlafonPutih(a);
    }

    if (!modeSolid) {
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
}

// ============================================================================
// RUANG KASIR (KIRI DEPAN) & SELURUH ISINYA
// ============================================================================

// [DIBUAT OLEH: RIPA] Donat 3D bermeses (menggunakan teknik glutSolidTorus seperti Pertemuan 11)
void gambarSatuDonat3D(float x, float y, float z, float rGlaze, float gGlaze, float bGlaze) {
    float radiusLubang = 0.036f;
    float tebalRoti    = 0.017f;

    glPushMatrix();
        glTranslatef(x, y, z);
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);

        // Roti donat coklat keemasan
        glColor3f(0.86f, 0.60f, 0.30f);
        glutSolidTorus(tebalRoti, radiusLubang, 14, 22);

        // Lapisan glaze atas
        glPushMatrix();
            glTranslatef(0.0f, 0.0f, 0.004f);
            glColor3f(rGlaze, gGlaze, bGlaze);
            glutSolidTorus(tebalRoti * 0.92f, radiusLubang, 12, 20);
        glPopMatrix();

        // Taburan meses warna-warni
        float warnaMeses[4][3] = {
            {1.00f, 1.00f, 1.00f},
            {1.00f, 0.90f, 0.25f},
            {0.45f, 0.88f, 1.00f},
            {0.55f, 0.22f, 0.15f}
        };
        for (int i = 0; i < 10; i++) {
            float sudut = (i * 36.0f) * PI / 180.0f;
            float mx = radiusLubang * cos(sudut);
            float my = radiusLubang * sin(sudut);
            glPushMatrix();
                glTranslatef(mx, my, tebalRoti + 0.003f);
                glRotatef(i * 42.0f, 0.0f, 0.0f, 1.0f);
                gambarBalok(0.012f, 0.004f, 0.004f,
                            warnaMeses[i % 4][0], warnaMeses[i % 4][1], warnaMeses[i % 4][2]);
            glPopMatrix();
        }
    glPopMatrix();
}

// [DIBUAT OLEH: RIPA] Box donat yang tutupnya bisa buka-tutup (engsel seperti kubus Pertemuan 8) + 4 donat di dalamnya
void gambarBoxDonat(float x, float y, float z) {
    aturKilauMaterial(0.25f, 20.0f);
    glPushMatrix();
        glTranslatef(x, y, z);

        // Alas dan 4 dinding kotak kardus box donat (warna krem-pink pastel)
        gambarBalok(0.32f, 0.012f, 0.32f, 0.94f, 0.88f, 0.80f); // alas
        glPushMatrix(); glTranslatef( 0.0f,  0.045f,  0.155f); gambarBalok(0.32f, 0.09f, 0.012f, 0.92f, 0.84f, 0.74f); glPopMatrix();
        glPushMatrix(); glTranslatef( 0.0f,  0.045f, -0.155f); gambarBalok(0.32f, 0.09f, 0.012f, 0.92f, 0.84f, 0.74f); glPopMatrix();
        glPushMatrix(); glTranslatef( 0.155f, 0.045f, 0.0f);   gambarBalok(0.012f, 0.09f, 0.32f, 0.90f, 0.82f, 0.72f); glPopMatrix();
        glPushMatrix(); glTranslatef(-0.155f, 0.045f, 0.0f);   gambarBalok(0.012f, 0.09f, 0.32f, 0.90f, 0.82f, 0.72f); glPopMatrix();

        // 4 donat 3D beraneka rasa di dalam box
        gambarSatuDonat3D(-0.07f, 0.028f, -0.07f, 0.98f, 0.52f, 0.68f); // Stroberi
        gambarSatuDonat3D( 0.07f, 0.028f, -0.07f, 0.36f, 0.20f, 0.12f); // Coklat
        gambarSatuDonat3D(-0.07f, 0.028f,  0.07f, 0.48f, 0.78f, 0.38f); // Matcha
        gambarSatuDonat3D( 0.07f, 0.028f,  0.07f, 0.98f, 0.92f, 0.72f); // Vanilla

        // Tutup box donat berengsel di sisi kiri (-X) agar terbuka ke arah barista
        glPushMatrix();
            glTranslatef(-0.16f, 0.09f, 0.0f);
            glRotatef(sudutTutupDonat, 0.0f, 0.0f, 1.0f);
            glTranslatef( 0.16f, 0.0f, 0.0f);
            gambarBalok(0.33f, 0.014f, 0.33f, 0.95f, 0.42f, 0.52f);
            // Pita/stiker putih di atas tutup box
            glTranslatef(0.0f, 0.010f, 0.0f);
            gambarBalok(0.14f, 0.005f, 0.08f, 0.98f, 0.98f, 0.98f);
        glPopMatrix();
    glPopMatrix();
}

// [DIBUAT OLEH: RIPA] Laptop kasir di atas meja L (bodi tipis + keyboard + touchpad + layar POS terbuka menghadap barista)
void gambarLaptopKasir(float x, float y, float z) {
    aturKilauMaterial(0.55f, 45.0f);
    glPushMatrix();
        glTranslatef(x, y, z);

        // 1. Bodi alas laptop tipis warna silver-abu metalik
        glPushMatrix();
            glTranslatef(0.0f, 0.010f, 0.0f);
            gambarBalok(0.36f, 0.018f, 0.24f, 0.72f, 0.74f, 0.78f);
        glPopMatrix();
        // Area keyboard hitam tipis di atas alas laptop
        glPushMatrix();
            glTranslatef(0.0f, 0.020f, 0.022f);
            gambarBalok(0.31f, 0.004f, 0.115f, 0.14f, 0.15f, 0.17f);
        glPopMatrix();
        // Touchpad di depan keyboard (sisi barista -Z)
        glPushMatrix();
            glTranslatef(0.0f, 0.020f, -0.075f);
            gambarBalok(0.095f, 0.004f, 0.055f, 0.58f, 0.60f, 0.64f);
        glPopMatrix();

        // 2. Engsel & Layar laptop terbuka miring ~108 derajat menghadap ke arah barista (-Z)
        glPushMatrix();
            glTranslatef(0.0f, 0.018f, 0.115f); // posisi engsel belakang
            // Batang engsel tipis
            gambarBalok(0.24f, 0.016f, 0.016f, 0.18f, 0.19f, 0.22f);
            // Putar daun layar ke atas & miring sedikit ke belakang
            glRotatef(18.0f, 1.0f, 0.0f, 0.0f);
            glTranslatef(0.0f, 0.125f, 0.0f);
            // Punggung & bezel layar tipis
            gambarBalok(0.36f, 0.24f, 0.012f, 0.70f, 0.72f, 0.76f);
            // Bezel hitam bagian dalam layar
            glPushMatrix();
                glTranslatef(0.0f, 0.0f, -0.006f);
                gambarBalok(0.345f, 0.225f, 0.004f, 0.10f, 0.11f, 0.13f);
            glPopMatrix();
            // Tampilan layar POS menyala lembut
            if (lampuNyala) aturEmisiMaterial(0.18f, 0.19f, 0.22f);
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, texLayarPOS);
            glColor3f(1.0f, 1.0f, 1.0f);
            glBegin(GL_QUADS);
                glNormal3f(0.0f, 0.0f, -1.0f);
                glTexCoord2f(0.0f, 0.0f); glVertex3f( 0.16f, -0.10f, -0.009f);
                glTexCoord2f(1.0f, 0.0f); glVertex3f(-0.16f, -0.10f, -0.009f);
                glTexCoord2f(1.0f, 1.0f); glVertex3f(-0.16f,  0.10f, -0.009f);
                glTexCoord2f(0.0f, 1.0f); glVertex3f( 0.16f,  0.10f, -0.009f);
            glEnd();
            glDisable(GL_TEXTURE_2D);
            aturEmisiMaterial(0.0f, 0.0f, 0.0f);
        glPopMatrix();
    glPopMatrix();
}

// [DIBUAT OLEH: RIPA] Botol sirup kopi di atas meja kasir
void gambarBotolSirup(float x, float y, float z, float r, float g, float b) {
    aturKilauMaterial(0.75f, 70.0f);
    glPushMatrix();
        glTranslatef(x, y, z);
        gambarSilinderTegak(0.036f, 0.036f, 0.18f, 14, r, g, b);
        glTranslatef(0.0f, 0.18f, 0.0f);
        gambarSilinderTegak(0.036f, 0.015f, 0.055f, 12, r, g, b);
        glTranslatef(0.0f, 0.055f, 0.0f);
        gambarSilinderTegak(0.017f, 0.017f, 0.03f, 12, 0.92f, 0.92f, 0.92f); // pump / tutup
    glPopMatrix();
}

// [DIBUAT OLEH: RIPA] Gelas kopi cup Belikopi (isi kopi susu + tutup + sedotan)
void gambarGelasKopi(float x, float y, float z) {
    aturKilauMaterial(0.55f, 45.0f);
    glPushMatrix();
        glTranslatef(x, y, z);
        gambarSilinderTegak(0.032f, 0.044f, 0.13f, 14, 0.82f, 0.64f, 0.48f); // kopi susu
        glTranslatef(0.0f, 0.13f, 0.0f);
        gambarSilinderTegak(0.046f, 0.046f, 0.012f, 14, 0.95f, 0.95f, 0.95f); // tutup cup
        // Sedotan hitam
        glTranslatef(0.01f, 0.005f, 0.0f);
        glRotatef(10.0f, 0.0f, 0.0f, 1.0f);
        gambarSilinderTegak(0.004f, 0.004f, 0.07f, 8, 0.12f, 0.12f, 0.14f);
    glPopMatrix();
}

// [DIBUAT OLEH: RIPA] Kursi kasir (1 unit di dalam ruang kasir)
void gambarKursiKasir(float x, float y, float z) {
    aturKilauMaterial(0.35f, 30.0f);
    glPushMatrix();
        glTranslatef(x, y, z);
        // 4 kaki besi hitam
        float kx[4] = { -0.16f, 0.16f, -0.16f, 0.16f };
        float kz[4] = { -0.16f, -0.16f, 0.16f, 0.16f };
        for (int i = 0; i < 4; i++) {
            glPushMatrix();
                glTranslatef(kx[i], 0.0f, kz[i]);
                gambarSilinderTegak(0.018f, 0.018f, 0.46f, 10, 0.15f, 0.15f, 0.17f);
            glPopMatrix();
        }
        // Dudukan bulat empuk
        glPushMatrix();
            glTranslatef(0.0f, 0.46f, 0.0f);
            gambarSilinderTegak(0.21f, 0.21f, 0.055f, 18, 0.20f, 0.20f, 0.23f);
        glPopMatrix();
        // Sandaran kecil
        glPushMatrix();
            glTranslatef(-0.17f, 0.65f, 0.0f);
            gambarBalok(0.035f, 0.34f, 0.32f, 0.20f, 0.20f, 0.23f);
        glPopMatrix();
    glPopMatrix();
}

// [DIBUAT OLEH: RIPA] Lampu sorot putih kecil di bawah topi kanopi ruang kasir (sesuai video referensi)
void gambarLampuSorotKasir(float x, float y, float z) {
    glPushMatrix();
        glTranslatef(x, y, z);
        gambarSilinderTegak(0.022f, 0.022f, 0.06f, 10, 0.94f, 0.95f, 0.96f);
        glTranslatef(0.0f, -0.02f, 0.0f);
        if (lampuNyala) aturEmisiMaterial(0.95f, 0.97f, 1.0f);
        gambarSilinderTegak(0.032f, 0.025f, 0.035f, 12, 0.96f, 0.97f, 0.99f);
        aturEmisiMaterial(0.0f, 0.0f, 0.0f);
    glPopMatrix();
}

// [DIBUAT OLEH: RIPA] Menggambar keseluruhan ruang kasir beserta isinya (meja L, barista, mesin kopi, dll)
void gambarRuangKasir() {
    // --- A. STRUKTUR DINDING RUANG KASIR (x: -3.20..-0.40, z: +1.90..+5.70, y: 0..2.75) ---
    aturKilauMaterial(0.28f, 24.0f);

    // Warna abu-abu modern dinding atas kasir (sama persis dengan latar logo belikopi.)
    float abuR = 0.737f, abuG = 0.761f, abuB = 0.792f;

    // 1. Dinding Depan Kasir (z = +5.62, sisakan celah rel 12cm di tepi kiri untuk jalur sliding rolling door!)
    // Bagian bawah keramik bata putih (y: 0..1.05)
    glPushMatrix();
        glTranslatef(-1.73f, 0.525f, 5.62f);
        gambarBalokTekstur(2.60f, 1.05f, 0.10f, texKeramikKasir, 2.5f, 1.1f);
    glPopMatrix();
    // Pilar kiri & kanan jendela depan (abu-abu bersih modern)
    glPushMatrix(); glTranslatef(-2.83f, 1.60f, 5.62f); gambarBalok(0.40f, 1.10f, 0.10f, abuR, abuG, abuB); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.70f, 1.60f, 5.62f); gambarBalok(0.54f, 1.10f, 0.10f, abuR, abuG, abuB); glPopMatrix();
    // Bagian atas dinding depan kasir (abu-abu polos, logo ditempel 1-sisi luar saja)
    glPushMatrix();
        glTranslatef(-1.73f, 2.45f, 5.62f);
        gambarBalok(2.60f, 0.60f, 0.10f, abuR, abuG, abuB);
    glPopMatrix();
    // Logo "belikopi." transparan (tanpa kotak latar) hanya di SISI LUAR (+Z)
    glPushMatrix();
        glTranslatef(-1.80f, 2.44f, 5.676f);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_ALPHA_TEST);
        glAlphaFunc(GL_GREATER, 0.08f);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, texSignBelikopi);
        glColor3f(1.0f, 1.0f, 1.0f);
        glBegin(GL_QUADS);
            glNormal3f(0.0f, 0.0f, 1.0f);
            glTexCoord2f(0.0f, 0.0f); glVertex3f(-0.52f, -0.21f, 0.0f);
            glTexCoord2f(1.0f, 0.0f); glVertex3f( 0.52f, -0.21f, 0.0f);
            glTexCoord2f(1.0f, 1.0f); glVertex3f( 0.52f,  0.21f, 0.0f);
            glTexCoord2f(0.0f, 1.0f); glVertex3f(-0.52f,  0.21f, 0.0f);
        glEnd();
        glDisable(GL_TEXTURE_2D);
        glDisable(GL_ALPHA_TEST);
        glDisable(GL_BLEND);
    glPopMatrix();

    // Bingkai putih jendela depan (TERLIHAT 2 DAUN JENDELA dengan tiang pemisah tengah)
    glPushMatrix(); glTranslatef(-1.80f, 1.06f, 5.71f); gambarBalokTekstur(1.78f, 0.05f, 0.24f, texKayuGelap, 1.5f, 1.0f); glPopMatrix();
    glPushMatrix(); glTranslatef(-1.80f, 2.13f, 5.62f); gambarBalok(1.74f, 0.055f, 0.12f, 0.97f, 0.97f, 0.98f); glPopMatrix();
    glPushMatrix(); glTranslatef(-1.80f, 1.08f, 5.62f); gambarBalok(1.74f, 0.045f, 0.12f, 0.97f, 0.97f, 0.98f); glPopMatrix();
    glPushMatrix(); glTranslatef(-2.63f, 1.60f, 5.62f); gambarBalok(0.055f, 1.10f, 0.12f, 0.97f, 0.97f, 0.98f); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.97f, 1.60f, 5.62f); gambarBalok(0.055f, 1.10f, 0.12f, 0.97f, 0.97f, 0.98f); glPopMatrix();
    // Tiang pemisah tengah & bingkai daun jendela depan (jelas membagi 2 jendela kiri & kanan)
    glPushMatrix(); glTranslatef(-1.80f, 1.60f, 5.62f); gambarBalok(0.055f, 1.06f, 0.11f, 0.97f, 0.97f, 0.98f); glPopMatrix();
    // 2 siku putih penyangga rak depan
    glPushMatrix(); glTranslatef(-2.35f, 0.88f, 5.70f); gambarBalok(0.03f, 0.28f, 0.14f, 0.96f, 0.97f, 0.98f); glPopMatrix();
    glPushMatrix(); glTranslatef(-1.25f, 0.88f, 5.70f); gambarBalok(0.03f, 0.28f, 0.14f, 0.96f, 0.97f, 0.98f); glPopMatrix();

    // 2. Dinding Kanan Kasir (x = -0.44, menghadap lorong masuk / jendela pengambilan)
    // Bagian bawah keramik bata putih (y: 0..1.05)
    glPushMatrix();
        glTranslatef(-0.44f, 0.525f, 3.80f);
        gambarBalokTekstur(0.10f, 1.05f, 3.74f, texKeramikKasir, 3.4f, 1.1f);
    glPopMatrix();
    // Pilar depan & belakang jendela kanan (abu-abu bersih modern)
    glPushMatrix(); glTranslatef(-0.44f, 1.60f, 5.34f); gambarBalok(0.10f, 1.10f, 0.66f, abuR, abuG, abuB); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.44f, 1.60f, 2.26f); gambarBalok(0.10f, 1.10f, 0.66f, abuR, abuG, abuB); glPopMatrix();
    // Bagian atas dinding kanan kasir (abu-abu polos, logo ditempel 1-sisi luar saja)
    glPushMatrix();
        glTranslatef(-0.44f, 2.45f, 3.80f);
        gambarBalok(0.10f, 0.60f, 3.74f, abuR, abuG, abuB);
    glPopMatrix();
    // Logo "belikopi." transparan (tanpa kotak latar) hanya di SISI LUAR (+X)
    glPushMatrix();
        glTranslatef(-0.384f, 2.44f, 3.30f);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_ALPHA_TEST);
        glAlphaFunc(GL_GREATER, 0.08f);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, texSignBelikopi);
        glColor3f(1.0f, 1.0f, 1.0f);
        glBegin(GL_QUADS);
            glNormal3f(1.0f, 0.0f, 0.0f);
            glTexCoord2f(0.0f, 0.0f); glVertex3f(0.0f, -0.21f,  0.54f);
            glTexCoord2f(1.0f, 0.0f); glVertex3f(0.0f, -0.21f, -0.54f);
            glTexCoord2f(1.0f, 1.0f); glVertex3f(0.0f,  0.21f, -0.54f);
            glTexCoord2f(0.0f, 1.0f); glVertex3f(0.0f,  0.21f,  0.54f);
        glEnd();
        glDisable(GL_TEXTURE_2D);
        glDisable(GL_ALPHA_TEST);
        glDisable(GL_BLEND);
    glPopMatrix();

    // Bingkai putih jendela kanan (TERLIHAT 2 DAUN JENDELA dengan tiang pemisah tengah seperti video)
    glPushMatrix(); glTranslatef(-0.33f, 1.06f, 3.80f); gambarBalokTekstur(0.24f, 0.05f, 2.58f, texKayuGelap, 2.0f, 1.0f); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.44f, 2.13f, 3.80f); gambarBalok(0.12f, 0.055f, 2.54f, 0.97f, 0.97f, 0.98f); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.44f, 1.08f, 3.80f); gambarBalok(0.12f, 0.045f, 2.54f, 0.97f, 0.97f, 0.98f); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.44f, 1.60f, 5.03f); gambarBalok(0.12f, 1.10f, 0.055f, 0.97f, 0.97f, 0.98f); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.44f, 1.60f, 2.57f); gambarBalok(0.12f, 1.10f, 0.055f, 0.97f, 0.97f, 0.98f); glPopMatrix();
    // Tiang pemisah tengah jendela kanan (membagi 2 jendela: panel kaca depan & panel pengambilan)
    glPushMatrix(); glTranslatef(-0.44f, 1.60f, 3.80f); gambarBalok(0.11f, 1.06f, 0.06f, 0.97f, 0.97f, 0.98f); glPopMatrix();
    // Bingkai dalam daun jendela kanan-belakang (terlihat seperti frame jendela kedua yang terbuka)
    glPushMatrix(); glTranslatef(-0.43f, 1.60f, 3.18f); gambarBalok(0.04f, 1.02f, 0.035f, 0.95f, 0.96f, 0.97f); glPopMatrix();
    // 2 siku putih penyangga rak kayu kanan
    glPushMatrix(); glTranslatef(-0.35f, 0.88f, 4.55f); gambarBalok(0.14f, 0.28f, 0.03f, 0.96f, 0.97f, 0.98f); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.35f, 0.88f, 3.05f); gambarBalok(0.14f, 0.28f, 0.03f, 0.96f, 0.97f, 0.98f); glPopMatrix();

    // 3. Pilar Sudut Putih Tebal & Topi Kanopi Atap (biar tidak kotak polos seperti ka'bah!)
    // Pilar utama sudut depan-kanan kasir (tebal & menonjol seperti di video 00:03.5)
    glPushMatrix();
        glTranslatef(-0.36f, 1.40f, 5.68f);
        gambarBalok(0.24f, 2.80f, 0.24f, 0.97f, 0.97f, 0.98f);
    glPopMatrix();
    // Pilar putih belakang-kanan kasir (menyangga kanopi kanan)
    glPushMatrix();
        glTranslatef(-0.36f, 1.40f, 1.96f);
        gambarBalok(0.22f, 2.80f, 0.20f, 0.97f, 0.97f, 0.98f);
    glPopMatrix();
    // Lis / bingkai topi kanopi atap putih tebal yang menjorok keluar di depan & kanan
    glPushMatrix(); glTranslatef(-1.66f, 2.84f, 5.80f); gambarBalok(3.08f, 0.20f, 0.24f, 0.97f, 0.98f, 0.99f); glPopMatrix(); // lis depan
    glPushMatrix(); glTranslatef(-0.22f, 2.84f, 3.84f); gambarBalok(0.24f, 0.20f, 4.12f, 0.97f, 0.98f, 0.99f); glPopMatrix(); // lis kanan
    glPushMatrix(); glTranslatef(-1.66f, 2.84f, 1.88f); gambarBalok(3.08f, 0.20f, 0.20f, 0.97f, 0.98f, 0.99f); glPopMatrix(); // lis belakang
    // Lampu sorot kecil di bawah topi kanopi (2 di depan, 2 di kanan seperti video 00:04.5-00:06.5)
    gambarLampuSorotKasir(-2.30f, 2.71f, 5.80f);
    gambarLampuSorotKasir(-1.25f, 2.71f, 5.80f);
    gambarLampuSorotKasir(-0.23f, 2.71f, 4.65f);
    gambarLampuSorotKasir(-0.23f, 2.71f, 3.05f);

    // 4. Dinding Belakang Kasir WARNA ABU-ABU (z = +1.92) + PINTU GESER PUTIH KISI HORIZONTAL MEPET KIRI
    // Sisi kanan pintu (x = -2.15..-0.40, full tinggi 2.75 warna ABU-ABU agar kontras dengan pintu putih!)
    glPushMatrix();
        glTranslatef(-1.275f, 1.375f, 1.92f);
        gambarBalok(1.75f, 2.75f, 0.10f, abuR, abuG, abuB);
    glPopMatrix();
    // Bagian atas pintu geser (x = -3.15..-2.15, y = 2.15..2.75 warna ABU-ABU)
    glPushMatrix();
        glTranslatef(-2.65f, 2.45f, 1.92f);
        gambarBalok(1.00f, 0.60f, 0.10f, abuR, abuG, abuB);
    glPopMatrix();
    // Rel pintu geser di atas pintu
    glPushMatrix();
        glTranslatef(-2.15f, 2.18f, 1.84f);
        gambarBalok(1.90f, 0.05f, 0.05f, 0.24f, 0.25f, 0.28f);
    glPopMatrix();
    // Daun PINTU GESER ruang kasir PUTIH POLOS BERKISI HORIZONTAL (mepet dinding kiri, menggeser ke +X!)
    float geserX = bukaanPintuKasir * 0.88f;
    glPushMatrix();
        glTranslatef(-2.60f + geserX, 1.07f, 1.85f);
        gambarBalokTekstur(0.90f, 2.14f, 0.055f, texPintuKasirPutih, 1.0f, 1.0f);
        // Pegangan pintu geser vertikal (sisi luar & sisi dalam) lengkap dengan dudukan bracket
        glPushMatrix();
            glTranslatef(0.34f, 0.0f, -0.055f);
            gambarBalok(0.026f, 0.30f, 0.022f, 0.14f, 0.15f, 0.17f);
            glPushMatrix(); glTranslatef(0.0f,  0.11f, 0.020f); gambarBalok(0.024f, 0.024f, 0.035f, 0.14f, 0.15f, 0.17f); glPopMatrix();
            glPushMatrix(); glTranslatef(0.0f, -0.11f, 0.020f); gambarBalok(0.024f, 0.024f, 0.035f, 0.14f, 0.15f, 0.17f); glPopMatrix();
        glPopMatrix();
        glPushMatrix();
            glTranslatef(0.34f, 0.0f, 0.055f);
            gambarBalok(0.026f, 0.30f, 0.022f, 0.14f, 0.15f, 0.17f);
            glPushMatrix(); glTranslatef(0.0f,  0.11f, -0.020f); gambarBalok(0.024f, 0.024f, 0.035f, 0.14f, 0.15f, 0.17f); glPopMatrix();
            glPushMatrix(); glTranslatef(0.0f, -0.11f, -0.020f); gambarBalok(0.024f, 0.024f, 0.035f, 0.14f, 0.15f, 0.17f); glPopMatrix();
        glPopMatrix();
    glPopMatrix();

    // 5. Atap Ruang Barista (SOLID di POV 2; di POV 1 digambar semi-transparan di fungsi kaca agar isi tetap terlihat)
    bool atapKasirTransparan = (modeKamera == 1 && posisiKameraAktualY > 2.2f);
    if (!atapKasirTransparan) {
        glPushMatrix();
            glTranslatef(-1.72f, 2.86f, 3.84f);
            gambarBalok(2.96f, 0.12f, 3.92f, 0.97f, 0.98f, 0.99f);
        glPopMatrix();
    }

    // --- B. MEJA BENTUK L DI DALAM RUANG KASIR ---
    aturKilauMaterial(0.28f, 24.0f);
    // Lengan 1 meja L (sejajar jendela depan: x = -2.98..-0.52, z = +4.95..+5.58, tinggi 0.90)
    glPushMatrix();
        glTranslatef(-1.75f, 0.43f, 5.265f);
        gambarBalok(2.46f, 0.86f, 0.62f, 0.88f, 0.88f, 0.86f); // kabinet putih bawah
    glPopMatrix();
    glPushMatrix();
        glTranslatef(-1.75f, 0.885f, 5.265f);
        gambarBalokTekstur(2.48f, 0.05f, 0.66f, texKayuTerang, 2.4f, 1.0f); // top table kayu
    glPopMatrix();

    // Lengan 2 meja L (sejajar jendela kanan: x = -1.10..-0.52, z = +2.10..+4.95, tinggi 0.90)
    glPushMatrix();
        glTranslatef(-0.81f, 0.43f, 3.525f);
        gambarBalok(0.58f, 0.86f, 2.85f, 0.88f, 0.88f, 0.86f);
    glPopMatrix();
    glPushMatrix();
        glTranslatef(-0.81f, 0.885f, 3.525f);
        gambarBalokTekstur(0.62f, 0.05f, 2.87f, texKayuTerang, 1.0f, 2.8f);
    glPopMatrix();

    // --- C. OBJEK DI ATAS MEJA L & DALAM KASIR ---
    // 1. Mesin Kopi Espresso (.OBJ) di sisi meja kanan-belakang, menghadap barista (-X)
    aturKilauMaterial(0.65f, 60.0f);
    glPushMatrix();
        glTranslatef(-0.82f, 0.91f, 2.75f);
        glRotatef(-90.0f, 0.0f, 1.0f, 0.0f);
        glScalef(0.95f, 0.95f, 0.95f);
        gambarModelOBJ(modelMesinKopi);
    glPopMatrix();

    // 2. Objek kasir yang bisa dipilih & digeser (4 botol sirup, 2 gelas kopi, box donat, laptop, kursi kasir)
    for (size_t i = 0; i < daftarObjekKasir.size(); i++) {
        const ObjekKasir& ok = daftarObjekKasir[i];
        glPushMatrix();
            glTranslatef(ok.x, ok.y, ok.z);
            glRotatef(ok.rotasiY, 0.0f, 1.0f, 0.0f);
            if (ok.jenis == 0) {
                gambarBotolSirup(0.0f, 0.0f, 0.0f, ok.r, ok.g, ok.b);
            } else if (ok.jenis == 1) {
                gambarGelasKopi(0.0f, 0.0f, 0.0f);
            } else if (ok.jenis == 2) {
                gambarBoxDonat(0.0f, 0.0f, 0.0f);
            } else if (ok.jenis == 3) {
                gambarLaptopKasir(0.0f, 0.0f, 0.0f);
            } else if (ok.jenis == 4) {
                gambarKursiKasir(0.0f, 0.0f, 0.0f);
            }
        glPopMatrix();

        // Gambar indikator emas bila sedang di Mode Dalam Kasir & objek ini yang dipilih
        if (modePilihan == 1 && (int)i == indeksKasir) {
            float naikTurun = 0.03f * sin(sudutIndikator * 0.08f);
            float tinggiPanah = (ok.jenis == 4) ? 1.05f : 0.42f;
            aturEmisiMaterial(0.95f, 0.78f, 0.10f);
            glPushMatrix();
                glTranslatef(ok.x, ok.y + 0.015f, ok.z);
                glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
                glColor3f(1.0f, 0.85f, 0.15f);
                glutSolidTorus(0.010f, ok.radiusIndikator, 8, 22);
            glPopMatrix();
            glPushMatrix();
                glTranslatef(ok.x, ok.y + tinggiPanah + naikTurun, ok.z);
                glRotatef(sudutIndikator, 0.0f, 1.0f, 0.0f);
                glColor3f(1.0f, 0.85f, 0.15f);
                glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
                glutSolidCone(0.055f, 0.11f, 10, 3);
            glPopMatrix();
            aturEmisiMaterial(0.0f, 0.0f, 0.0f);
        }
    }
    // 1 cup siap diambil di rak jendela luar (statis)
    gambarGelasKopi(-0.32f, 1.085f, 3.95f);

    // 3. Manusia Penjual / Barista bercelmek (.OBJ) menghadap jendela pengambilan (+X)
    aturKilauMaterial(0.15f, 14.0f);
    glPushMatrix();
        glTranslatef(-1.62f, 0.0f, 3.75f);
        glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
        gambarModelOBJ(modelBarista);
    glPopMatrix();
}

// [DIBUAT OLEH: RIPA] Menggambar kaca transparan pada 2 daun jendela depan & 2 daun jendela kanan + stiker + atap kasir
void gambarKacaDanAtapKasirTransparan() {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    aturKilauMaterial(0.90f, 95.0f);

    // 1. KACA JENDELA DEPAN (daun kiri kaca penuh + stiker "pesan", daun kanan terbuka di bagian transaksi)
    // Kaca daun kiri depan (x = -2.60..-1.83, y = 1.10..2.10)
    glColor4f(0.76f, 0.88f, 0.95f, 0.30f);
    glBegin(GL_QUADS);
        glNormal3f(0.0f, 0.0f, 1.0f);
        glVertex3f(-2.60f, 1.10f, 5.62f);
        glVertex3f(-1.83f, 1.10f, 5.62f);
        glVertex3f(-1.83f, 2.10f, 5.62f);
        glVertex3f(-2.60f, 2.10f, 5.62f);
    glEnd();
    // Garis pantulan cahaya kaca depan kiri
    glColor4f(1.0f, 1.0f, 1.0f, 0.24f);
    glBegin(GL_QUADS);
        glNormal3f(0.0f, 0.0f, 1.0f);
        glVertex3f(-2.48f, 1.16f, 5.63f);
        glVertex3f(-2.34f, 1.16f, 5.63f);
        glVertex3f(-1.95f, 2.04f, 5.63f);
        glVertex3f(-2.09f, 2.04f, 5.63f);
    glEnd();
    // Kaca bagian atas daun kanan depan (terbuka di bawah untuk pesan)
    glColor4f(0.76f, 0.88f, 0.95f, 0.24f);
    glBegin(GL_QUADS);
        glNormal3f(0.0f, 0.0f, 1.0f);
        glVertex3f(-1.77f, 1.65f, 5.62f);
        glVertex3f(-1.00f, 1.65f, 5.62f);
        glVertex3f(-1.00f, 2.10f, 5.62f);
        glVertex3f(-1.77f, 2.10f, 5.62f);
    glEnd();

    // 2. KACA JENDELA KANAN (daun depan kaca penuh + stiker "ambil di sini", daun belakang kaca geser terbuka)
    // Kaca daun depan kanan (z = +3.83..+5.00, y = 1.10..2.10)
    glColor4f(0.76f, 0.88f, 0.95f, 0.30f);
    glBegin(GL_QUADS);
        glNormal3f(1.0f, 0.0f, 0.0f);
        glVertex3f(-0.44f, 1.10f, 5.00f);
        glVertex3f(-0.44f, 1.10f, 3.83f);
        glVertex3f(-0.44f, 2.10f, 3.83f);
        glVertex3f(-0.44f, 2.10f, 5.00f);
    glEnd();
    // Garis pantulan cahaya kaca kanan depan
    glColor4f(1.0f, 1.0f, 1.0f, 0.24f);
    glBegin(GL_QUADS);
        glNormal3f(1.0f, 0.0f, 0.0f);
        glVertex3f(-0.43f, 1.16f, 4.78f);
        glVertex3f(-0.43f, 1.16f, 4.62f);
        glVertex3f(-0.43f, 2.04f, 4.02f);
        glVertex3f(-0.43f, 2.04f, 4.18f);
    glEnd();
    // Kaca panel kedua kanan (tergeser separuh di z = 3.18..3.77, bagian z = 2.60..3.18 terbuka)
    glColor4f(0.76f, 0.88f, 0.95f, 0.26f);
    glBegin(GL_QUADS);
        glNormal3f(1.0f, 0.0f, 0.0f);
        glVertex3f(-0.43f, 1.10f, 3.77f);
        glVertex3f(-0.43f, 1.10f, 3.18f);
        glVertex3f(-0.43f, 2.10f, 3.18f);
        glVertex3f(-0.43f, 2.10f, 3.77f);
    glEnd();

    // 3. Atap Ruang Barista versi semi-transparan di POV 1 (agar atap tetap terlihat tapi isi kasir tidak tertutup)
    bool atapKasirTransparan = (modeKamera == 1 && posisiKameraAktualY > 2.2f);
    if (atapKasirTransparan) {
        glPushMatrix();
            glTranslatef(-1.72f, 2.86f, 3.84f);
            gambarBalok(2.90f, 0.08f, 3.86f, 0.94f, 0.96f, 0.98f, 0.24f);
        glPopMatrix();
    }

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    // 4. Stiker putih "pesan di sini." & "ambil di sini." di sisi luar kaca (solid agar terbaca tajam)
    glEnable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
    // Stiker "pesan di sini." di jendela depan kiri atas
    glBindTexture(GL_TEXTURE_2D, texStikerPesan);
    glBegin(GL_QUADS);
        glNormal3f(0.0f, 0.0f, 1.0f);
        glTexCoord2f(0.0f, 0.0f); glVertex3f(-2.46f, 1.66f, 5.635f);
        glTexCoord2f(1.0f, 0.0f); glVertex3f(-2.14f, 1.66f, 5.635f);
        glTexCoord2f(1.0f, 1.0f); glVertex3f(-2.14f, 1.98f, 5.635f);
        glTexCoord2f(0.0f, 1.0f); glVertex3f(-2.46f, 1.98f, 5.635f);
    glEnd();
    // Stiker "ambil di sini." di jendela kanan depan atas (sesuai video 00:07.0)
    glBindTexture(GL_TEXTURE_2D, texStikerAmbil);
    glBegin(GL_QUADS);
        glNormal3f(1.0f, 0.0f, 0.0f);
        glTexCoord2f(0.0f, 0.0f); glVertex3f(-0.425f, 1.66f, 4.78f);
        glTexCoord2f(1.0f, 0.0f); glVertex3f(-0.425f, 1.66f, 4.44f);
        glTexCoord2f(1.0f, 1.0f); glVertex3f(-0.425f, 2.00f, 4.44f);
        glTexCoord2f(0.0f, 1.0f); glVertex3f(-0.425f, 2.00f, 4.78f);
    glEnd();
    glDisable(GL_TEXTURE_2D);
}

// ============================================================================
// POT BUNGA DI DEPAN KASIR (.OBJ) + EMBER PENYIRAM & ANIMASI AIR
// ============================================================================

// [DIBUAT OLEH: RIPA] Pot bunga kecil di depan kasir (.OBJ) + ember penyiram & animasi tetesan air
void gambarBungaDanEmber() {
    float potX = -0.10f;
    float potZ =  2.18f;

    // 1. Pot keramik putih kecil di sudut depan-kanan ruang kasir
    aturKilauMaterial(0.45f, 40.0f);
    glPushMatrix();
        glTranslatef(potX, 0.0f, potZ);
        gambarSilinderTegak(0.13f, 0.17f, 0.26f, 18, 0.95f, 0.95f, 0.94f);
        // Tanah coklat gelap di dalam pot
        glTranslatef(0.0f, 0.24f, 0.0f);
        gambarSilinderTegak(0.155f, 0.155f, 0.025f, 16, 0.30f, 0.20f, 0.12f);

        // Tanaman / Bunga (.OBJ) yang membesar sesuai skalaBunga saat disiram!
        aturKilauMaterial(0.20f, 18.0f);
        glPushMatrix();
            glTranslatef(0.0f, 0.01f, 0.0f);
            glScalef(skalaBunga, skalaBunga, skalaBunga);
            gambarModelOBJ(modelBunga);
        glPopMatrix();
    glPopMatrix();

    // 2. Ember penyiram (terletak di samping pot, terangkat & miring saat tombol G ditekan)
    float angkatY = 0.0f;
    float geserX  = 0.0f;
    float miringZ = 0.0f;

    if (sedangMenyiram) {
        // Gerakan halus naik -> miring tuang air -> turun kembali
        float kurva = sin(waktuSiram * PI); // 0 -> 1 -> 0
        angkatY = kurva * 0.65f;
        geserX  = -kurva * 0.22f;
        miringZ = kurva * 52.0f;
    }

    aturKilauMaterial(0.40f, 30.0f);
    glPushMatrix();
        glTranslatef(potX + 0.44f + geserX, angkatY, potZ + 0.02f);
        glRotatef(miringZ, 0.0f, 0.0f, 1.0f);

        // Badan ember biru (silinder meruncing)
        gambarSilinderTegak(0.095f, 0.125f, 0.22f, 16, 0.18f, 0.48f, 0.78f, false, true);
        // Permukaan air biru muda di dalam ember
        glPushMatrix();
            glTranslatef(0.0f, 0.17f, 0.0f);
            gambarSilinderTegak(0.112f, 0.112f, 0.01f, 14, 0.45f, 0.78f, 0.98f);
        glPopMatrix();
        // Bibir atas ember
        glPushMatrix();
            glTranslatef(0.0f, 0.22f, 0.0f);
            glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
            glColor3f(0.14f, 0.38f, 0.66f);
            glutSolidTorus(0.010f, 0.125f, 8, 18);
        glPopMatrix();
        // Gagang lengkung ember
        glPushMatrix();
            glTranslatef(0.0f, 0.22f, 0.0f);
            glColor3f(0.75f, 0.78f, 0.82f);
            glutSolidTorus(0.006f, 0.125f, 6, 16);
        glPopMatrix();
    glPopMatrix();

    // 3. Efek tetesan air biru jatuh ke pot ketika ember sedang miring menyiram
    if (sedangMenyiram && waktuSiram > 0.20f && waktuSiram < 0.80f) {
        aturKilauMaterial(0.80f, 80.0f);
        for (int i = 0; i < 6; i++) {
            float fase = fmod(waktuSiram * 5.0f + i * 0.18f, 1.0f);
            float tx = potX + 0.04f - fase * 0.05f + ((i % 3) - 1) * 0.03f;
            float ty = 0.74f - fase * 0.48f;
            float tz = potZ + ((i % 2) ? 0.025f : -0.025f);
            glPushMatrix();
                glTranslatef(tx, ty, tz);
                glColor3f(0.42f, 0.82f, 1.0f);
                glutSolidSphere(0.015f, 8, 8);
            glPopMatrix();
        }
    }
}

// ============================================================================
// BANGKU BALOK PANJANG (2 UNIT STATIS: KANAN & BELAKANG) & PERABOT PENGUNJUNG
// ============================================================================

// [DIBUAT OLEH: NESYA] 2 bangku balok statis (dinding kanan & dinding belakang) + Pengunjung 1 duduk
void gambarBangkuPanjangStatis() {
    aturKilauMaterial(0.25f, 22.0f);

    // Bangku Balok 1: Sebelah kanan pas di antara Tiang 3 (z=0.10) dan Tiang 4 (z=-3.05)
    glPushMatrix();
        glTranslatef(2.83f, 0.225f, -1.475f);
        gambarBalokTekstur(0.54f, 0.45f, 2.86f, texKayuTerang, 1.0f, 2.2f);
        // Garis pemisah papan depan
        glTranslatef(-0.275f, 0.0f, 0.0f);
        gambarBalok(0.01f, 0.42f, 0.02f, 0.48f, 0.36f, 0.24f);
    glPopMatrix();

    // Bangku Balok 2: Sebelah belakang (menempel di bawah dinding kisi-kisi, berhenti sebelum bagian putih pojok kanan)
    glPushMatrix();
        glTranslatef(-0.52f, 0.225f, -5.65f);
        gambarBalokTekstur(4.85f, 0.45f, 0.54f, texKayuTerang, 3.2f, 1.0f);
        // Garis pemisah papan depan
        glTranslatef(0.0f, 0.0f, 0.275f);
        gambarBalok(0.02f, 0.42f, 0.01f, 0.48f, 0.36f, 0.24f);
    glPopMatrix();

    // Pengunjung 1: Duduk santai di Bangku Balok Belakang menghadap ke meja tengah belakang (+Z)
    aturKilauMaterial(0.15f, 14.0f);
    glPushMatrix();
        glTranslatef(-0.55f, 0.0f, -5.54f);
        gambarModelOBJ(modelPengunjung1);
    glPopMatrix();
}

// [DIBUAT OLEH: NESYA] Meja bundar hitam kaki besi (seperti di video detik 00:15-00:17)
void gambarMejaBundarHitam() {
    aturKilauMaterial(0.45f, 40.0f);
    // Daun meja bundar hitam tipis dengan pinggiran raised lip
    glPushMatrix();
        glTranslatef(0.0f, 0.56f, 0.0f);
        gambarSilinderTegak(0.32f, 0.32f, 0.025f, 22, 0.13f, 0.13f, 0.15f);
        glTranslatef(0.0f, 0.025f, 0.0f);
        glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
        glColor3f(0.11f, 0.11f, 0.13f);
        glutSolidTorus(0.010f, 0.315f, 8, 22);
    glPopMatrix();
    // 3 kaki besi tipis miring sedikit keluar
    for (int i = 0; i < 3; i++) {
        float sudut = i * 120.0f;
        glPushMatrix();
            glRotatef(sudut, 0.0f, 1.0f, 0.0f);
            glTranslatef(0.20f, 0.0f, 0.0f);
            glRotatef(-8.0f, 0.0f, 0.0f, 1.0f);
            gambarSilinderTegak(0.014f, 0.014f, 0.57f, 10, 0.12f, 0.12f, 0.14f);
        glPopMatrix();
    }
    // Palang penguat bawah
    glPushMatrix();
        glTranslatef(0.0f, 0.20f, 0.0f);
        glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
        glColor3f(0.12f, 0.12f, 0.14f);
        glutSolidTorus(0.008f, 0.17f, 6, 18);
    glPopMatrix();
}

// [DIBUAT OLEH: NESYA] Kursi stool bundar hitam (seperti di video detik 00:15-00:17)
void gambarKursiStoolHitam() {
    aturKilauMaterial(0.45f, 40.0f);
    // Dudukan bulat hitam
    glPushMatrix();
        glTranslatef(0.0f, 0.44f, 0.0f);
        gambarSilinderTegak(0.18f, 0.18f, 0.025f, 20, 0.14f, 0.14f, 0.16f);
    glPopMatrix();
    // 4 kaki besi tipis
    for (int i = 0; i < 4; i++) {
        glPushMatrix();
            glRotatef(i * 90.0f + 45.0f, 0.0f, 1.0f, 0.0f);
            glTranslatef(0.14f, 0.0f, 0.0f);
            glRotatef(-6.0f, 0.0f, 0.0f, 1.0f);
            gambarSilinderTegak(0.012f, 0.012f, 0.45f, 8, 0.12f, 0.12f, 0.14f);
        glPopMatrix();
    }
}

// [DIBUAT OLEH: NESYA] Meja kotak besar (muat 6 kursi: 3 di kiri + 3 di kanan)
void gambarMejaKotakBesar() {
    aturKilauMaterial(0.30f, 25.0f);
    glPushMatrix();
        glTranslatef(0.0f, 0.72f, 0.0f);
        gambarBalokTekstur(0.84f, 0.048f, 1.56f, texKayuTerang, 1.0f, 1.8f);
    glPopMatrix();
    float kx[4] = { -0.36f, 0.36f, -0.36f, 0.36f };
    float kz[4] = { -0.70f, -0.70f, 0.70f, 0.70f };
    for (int i = 0; i < 4; i++) {
        glPushMatrix();
            glTranslatef(kx[i], 0.35f, kz[i]);
            gambarBalok(0.04f, 0.70f, 0.04f, 0.14f, 0.14f, 0.16f);
        glPopMatrix();
    }
    // Palang penghubung bawah rangka besi meja
    glPushMatrix(); glTranslatef(0.0f, 0.22f, -0.70f); gambarBalok(0.72f, 0.025f, 0.025f, 0.14f, 0.14f, 0.16f); glPopMatrix();
    glPushMatrix(); glTranslatef(0.0f, 0.22f,  0.70f); gambarBalok(0.72f, 0.025f, 0.025f, 0.14f, 0.14f, 0.16f); glPopMatrix();
}

// [DIBUAT OLEH: NESYA] Kursi cafe rangka besi hitam dengan sandaran (area kiri & belakang)
void gambarKursiCafeHitam() {
    aturKilauMaterial(0.35f, 30.0f);
    float kx[4] = { -0.17f, 0.17f, -0.17f, 0.17f };
    float kz[4] = { -0.17f, -0.17f, 0.17f, 0.17f };
    for (int i = 0; i < 4; i++) {
        glPushMatrix();
            glTranslatef(kx[i], 0.225f, kz[i]);
            gambarBalok(0.025f, 0.45f, 0.025f, 0.14f, 0.14f, 0.16f);
        glPopMatrix();
    }
    // Dudukan kayu gelap
    glPushMatrix();
        glTranslatef(0.0f, 0.455f, 0.0f);
        gambarBalokTekstur(0.40f, 0.035f, 0.40f, texKayuGelap, 1.0f, 1.0f);
    glPopMatrix();
    // Tiang & bilah sandaran belakang
    glPushMatrix(); glTranslatef(-0.17f, 0.66f, -0.17f); gambarBalok(0.025f, 0.42f, 0.025f, 0.14f, 0.14f, 0.16f); glPopMatrix();
    glPushMatrix(); glTranslatef( 0.17f, 0.66f, -0.17f); gambarBalok(0.025f, 0.42f, 0.025f, 0.14f, 0.14f, 0.16f); glPopMatrix();
    glPushMatrix(); glTranslatef( 0.0f,  0.80f, -0.17f); gambarBalok(0.38f, 0.12f, 0.03f, 0.16f, 0.16f, 0.18f); glPopMatrix();
}

// [DIBUAT OLEH: NESYA] Menggambar indikator emas menyala (cincin lantai + panah berputar) pada perabot yang dipilih
void gambarIndikatorPilihan(const Perabot& p) {
    float naikTurun = 0.06f * sin(sudutIndikator * 0.08f);
    aturEmisiMaterial(0.95f, 0.78f, 0.10f);

    // 1. Cincin penanda di lantai mengelilingi perabot
    glPushMatrix();
        glTranslatef(p.x, 0.025f, p.z);
        glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
        glColor3f(1.0f, 0.85f, 0.15f);
        glutSolidTorus(0.018f, p.radiusTabrak + 0.08f, 8, 28);
    glPopMatrix();

    // 2. Penanda panah melayang & berputar di atas perabot
    glPushMatrix();
        glTranslatef(p.x, 1.15f + naikTurun, p.z);
        glRotatef(sudutIndikator, 0.0f, 1.0f, 0.0f);
        glColor3f(1.0f, 0.85f, 0.15f);
        glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
        glutSolidCone(0.11f, 0.22f, 12, 4);
    glPopMatrix();

    aturEmisiMaterial(0.0f, 0.0f, 0.0f);
}

// [DIBUAT OLEH: NESYA] Menggambar seluruh perabot pengunjung (meja/kursi) + orang duduk & sajian kopi/donat
void gambarSemuaPerabotPengunjung() {
    for (size_t i = 0; i < daftarPerabot.size(); i++) {
        const Perabot& p = daftarPerabot[i];
        glPushMatrix();
            glTranslatef(p.x, 0.0f, p.z);
            glRotatef(p.rotasiY, 0.0f, 1.0f, 0.0f);
            switch (p.jenis) {
                case MEJA_BUNDAR_HITAM: gambarMejaBundarHitam(); break;
                case KURSI_STOOL_HITAM: gambarKursiStoolHitam(); break;
                case MEJA_KOTAK_BESAR:  gambarMejaKotakBesar();  break;
                case KURSI_CAFE_HITAM:  gambarKursiCafeHitam();  break;
            }

            // Sajian 2 minuman kopi + piring berisi 2 donat 3D di atas Meja Bundar Belakang 2 (tengah)
            if (p.nama == "Meja Bundar Belakang 2") {
                gambarGelasKopi(-0.08f, 0.585f, -0.15f); // Minuman untuk Pengunjung 1
                gambarGelasKopi( 0.08f, 0.585f,  0.15f); // Minuman untuk Pengunjung 2
                // Piring putih kecil + 2 donat bermeses di tengah meja
                aturKilauMaterial(0.60f, 55.0f);
                glPushMatrix();
                    glTranslatef(0.04f, 0.585f, -0.01f);
                    gambarSilinderTegak(0.105f, 0.125f, 0.014f, 18, 0.96f, 0.97f, 0.98f);
                    gambarSatuDonat3D(-0.042f, 0.026f,  0.015f, 0.98f, 0.52f, 0.68f); // Donat Stroberi
                    gambarSatuDonat3D( 0.042f, 0.026f, -0.015f, 0.36f, 0.20f, 0.12f); // Donat Coklat
                glPopMatrix();
            }

            // Sajian 3 minuman kopi + 1 laptop di atas Meja Kotak Besar 1 (untuk 3 orang yang sedang ngopi)
            if (p.nama == "Meja Kotak Besar 1") {
                gambarGelasKopi(-0.22f, 0.745f,  0.48f); // Kopi untuk orang di Kursi 1-A
                gambarGelasKopi(-0.22f, 0.745f, -0.48f); // Kopi untuk orang di Kursi 1-C
                gambarGelasKopi( 0.22f, 0.745f,  0.22f); // Kopi untuk orang di Kursi 1-E
                // 1 Laptop menghadap ke arah orang di Kursi Meja Besar 1-E (+X)
                glPushMatrix();
                    glTranslatef(0.14f, 0.745f, -0.04f);
                    glRotatef(-90.0f, 0.0f, 1.0f, 0.0f);
                    gambarLaptopKasir(0.0f, 0.0f, 0.0f);
                glPopMatrix();
            }

            // 3 Orang duduk sedang ngopi di Meja Kotak Besar 1
            if (p.nama == "Kursi Meja Besar 1-A" || p.nama == "Kursi Meja Besar 1-E") {
                aturKilauMaterial(0.15f, 14.0f);
                glPushMatrix();
                    glTranslatef(0.0f, 0.0f, 0.02f);
                    gambarModelOBJ(modelPengunjung1);
                glPopMatrix();
            }
            if (p.nama == "Kursi Meja Besar 1-C") {
                aturKilauMaterial(0.15f, 14.0f);
                glPushMatrix();
                    glTranslatef(0.0f, 0.0f, 0.02f);
                    gambarModelOBJ(modelPengunjung2);
                glPopMatrix();
            }

            // Pengunjung 2: Duduk di Kursi Belakang 2 berhadapan langsung dengan Pengunjung 1!
            if (p.nama == "Kursi Belakang 2") {
                aturKilauMaterial(0.15f, 14.0f);
                glPushMatrix();
                    glTranslatef(0.0f, 0.0f, 0.02f);
                    gambarModelOBJ(modelPengunjung2);
                glPopMatrix();
            }
        glPopMatrix();

        if (modePilihan == 0 && (int)i == indeksPilihan) {
            gambarIndikatorPilihan(p);
        }
    }
}

// ============================================================================
// INISIALISASI DAFTAR PERABOT & DETEKSI TABRAKAN (COLLISION DETECTION)
// ============================================================================

// [DIBUAT OLEH: NESYA (Perabot Luar) & RIPA (Objek Kasir)] Inisialisasi posisi awal semua objek interaktif
void inisialisasiPerabot() {
    daftarPerabot.clear();

    // 1. Bagian Depan Kanan (TANPA MEJA & TANPA BANGKU BALOK: cukup kursi bulat berjejer rapi!)
    daftarPerabot.push_back({ "Kursi Bulat Depan 1",  KURSI_STOOL_HITAM,  2.66f,  5.05f,   0.0f, 0.20f });
    daftarPerabot.push_back({ "Kursi Bulat Depan 2",  KURSI_STOOL_HITAM,  2.66f,  4.48f,   0.0f, 0.20f });
    daftarPerabot.push_back({ "Kursi Bulat Depan 3",  KURSI_STOOL_HITAM,  2.66f,  3.91f,   0.0f, 0.20f });
    daftarPerabot.push_back({ "Kursi Bulat Depan 4",  KURSI_STOOL_HITAM,  2.66f,  3.34f,   0.0f, 0.20f });

    // 2. Bagian Kanan Tengah (segmen #belikopibarukamu depan Bangku Balok 1: meja bundar & kursi bulat)
    daftarPerabot.push_back({ "Meja Bundar Kanan 1",  MEJA_BUNDAR_HITAM,  1.88f, -0.68f,   0.0f, 0.34f });
    daftarPerabot.push_back({ "Kursi Bulat Kanan 1",  KURSI_STOOL_HITAM,  1.20f, -0.40f,   0.0f, 0.20f });
    daftarPerabot.push_back({ "Kursi Bulat Kanan 2",  KURSI_STOOL_HITAM,  1.20f, -0.96f,   0.0f, 0.20f });
    daftarPerabot.push_back({ "Meja Bundar Kanan 2",  MEJA_BUNDAR_HITAM,  1.88f, -2.25f,   0.0f, 0.34f });
    daftarPerabot.push_back({ "Kursi Bulat Kanan 3",  KURSI_STOOL_HITAM,  1.20f, -1.97f,   0.0f, 0.20f });
    daftarPerabot.push_back({ "Kursi Bulat Kanan 4",  KURSI_STOOL_HITAM,  1.20f, -2.53f,   0.0f, 0.20f });

    // 3. Bagian Belakang (depan Bangku Balok 2: 3 meja bundar + 3 kursi hitam sesuai video)
    daftarPerabot.push_back({ "Meja Bundar Belakang 1", MEJA_BUNDAR_HITAM, -1.90f, -4.65f,   0.0f, 0.34f });
    daftarPerabot.push_back({ "Kursi Belakang 1",       KURSI_CAFE_HITAM,  -1.90f, -3.95f, 180.0f, 0.24f });
    daftarPerabot.push_back({ "Meja Bundar Belakang 2", MEJA_BUNDAR_HITAM, -0.55f, -4.65f,   0.0f, 0.34f });
    daftarPerabot.push_back({ "Kursi Belakang 2",       KURSI_CAFE_HITAM,  -0.55f, -3.95f, 180.0f, 0.24f });
    daftarPerabot.push_back({ "Meja Bundar Belakang 3", MEJA_BUNDAR_HITAM,  0.80f, -4.65f,   0.0f, 0.34f });
    daftarPerabot.push_back({ "Kursi Belakang 3",       KURSI_CAFE_HITAM,   0.80f, -3.95f, 180.0f, 0.24f });

    // 4. Dua Meja Kotak Besar + 6 Kursi per Meja (digeser ke belakang agar akses pintu ruang kasir lega!)
    daftarPerabot.push_back({ "Meja Kotak Besar 1",   MEJA_KOTAK_BESAR,  -1.78f, -0.30f,   0.0f, 0.50f });
    daftarPerabot.push_back({ "Kursi Meja Besar 1-A", KURSI_CAFE_HITAM,  -2.55f,  0.23f,  90.0f, 0.22f });
    daftarPerabot.push_back({ "Kursi Meja Besar 1-B", KURSI_CAFE_HITAM,  -2.55f, -0.30f,  90.0f, 0.22f });
    daftarPerabot.push_back({ "Kursi Meja Besar 1-C", KURSI_CAFE_HITAM,  -2.55f, -0.83f,  90.0f, 0.22f });
    daftarPerabot.push_back({ "Kursi Meja Besar 1-D", KURSI_CAFE_HITAM,  -1.01f,  0.23f, -90.0f, 0.22f });
    daftarPerabot.push_back({ "Kursi Meja Besar 1-E", KURSI_CAFE_HITAM,  -1.01f, -0.30f, -90.0f, 0.22f });
    daftarPerabot.push_back({ "Kursi Meja Besar 1-F", KURSI_CAFE_HITAM,  -1.01f, -0.83f, -90.0f, 0.22f });

    daftarPerabot.push_back({ "Meja Kotak Besar 2",   MEJA_KOTAK_BESAR,  -1.78f, -2.45f,   0.0f, 0.50f });
    daftarPerabot.push_back({ "Kursi Meja Besar 2-A", KURSI_CAFE_HITAM,  -2.55f, -1.92f,  90.0f, 0.22f });
    daftarPerabot.push_back({ "Kursi Meja Besar 2-B", KURSI_CAFE_HITAM,  -2.55f, -2.45f,  90.0f, 0.22f });
    daftarPerabot.push_back({ "Kursi Meja Besar 2-C", KURSI_CAFE_HITAM,  -2.55f, -2.98f,  90.0f, 0.22f });
    daftarPerabot.push_back({ "Kursi Meja Besar 2-D", KURSI_CAFE_HITAM,  -1.01f, -1.92f, -90.0f, 0.22f });
    daftarPerabot.push_back({ "Kursi Meja Besar 2-E", KURSI_CAFE_HITAM,  -1.01f, -2.45f, -90.0f, 0.22f });
    daftarPerabot.push_back({ "Kursi Meja Besar 2-F", KURSI_CAFE_HITAM,  -1.01f, -2.98f, -90.0f, 0.22f });

    // 5. Objek di dalam ruang kasir (atas meja L) yang bisa digeser saat Mode Dalam Kasir (tombol M)
    daftarObjekKasir.clear();
    daftarObjekKasir.push_back({ "Botol Sirup Karamel",  0, -0.82f, 0.91f, 3.30f, 0.0f, 0.72f, 0.28f, 0.16f, 0.075f });
    daftarObjekKasir.push_back({ "Botol Sirup Matcha",   0, -0.82f, 0.91f, 3.42f, 0.0f, 0.25f, 0.58f, 0.24f, 0.075f });
    daftarObjekKasir.push_back({ "Botol Sirup Stroberi", 0, -0.82f, 0.91f, 3.54f, 0.0f, 0.78f, 0.18f, 0.30f, 0.075f });
    daftarObjekKasir.push_back({ "Botol Sirup Hazelnut", 0, -0.82f, 0.91f, 3.66f, 0.0f, 0.42f, 0.24f, 0.14f, 0.075f });
    daftarObjekKasir.push_back({ "Gelas Kopi 1",         1, -0.80f, 0.91f, 3.96f, 0.0f, 0.0f,  0.0f,  0.0f,  0.080f });
    daftarObjekKasir.push_back({ "Gelas Kopi 2",         1, -0.74f, 0.91f, 4.10f, 0.0f, 0.0f,  0.0f,  0.0f,  0.080f });
    daftarObjekKasir.push_back({ "Box Donat",            2, -0.80f, 0.91f, 4.52f, 0.0f, 0.0f,  0.0f,  0.0f,  0.240f });
    daftarObjekKasir.push_back({ "Laptop Kasir",         3, -1.75f, 0.91f, 5.25f, 0.0f, 0.0f,  0.0f,  0.0f,  0.240f });
    daftarObjekKasir.push_back({ "Kursi Kasir",          4, -2.35f, 0.00f, 3.45f, 0.0f, 0.0f,  0.0f,  0.0f,  0.280f });
}

// [DIBUAT OLEH: BERSAMA / UTILITAS TIM] Mengecek irisan lingkaran dengan kotak AABB (dasar collision)
bool cekTabrakKotak(float cx, float cz, float r, float minX, float maxX, float minZ, float maxZ) {
    float dekatX = (cx < minX) ? minX : ((cx > maxX) ? maxX : cx);
    float dekatZ = (cz < minZ) ? minZ : ((cz > maxZ) ? maxZ : cz);
    float dx = cx - dekatX;
    float dz = cz - dekatZ;
    return (dx * dx + dz * dz) < (r * r);
}

// [DIBUAT OLEH: RIPA] Deteksi tabrakan objek di dalam ruang kasir agar tidak saling menembus
bool cekTabrakanObjekKasir(int idx, float calonX, float calonZ) {
    const ObjekKasir& ok = daftarObjekKasir[idx];

    if (ok.jenis == 4) {
        // Kursi Kasir (di lantai y=0): cek batas ruang kasir & barista
        if (calonX < -2.85f || calonX > -1.35f) return true;
        if (calonZ <  2.25f || calonZ >  4.70f) return true;
        // Tabrakan dengan barista di (-1.62, 3.75)
        float dxB = calonX - (-1.62f);
        float dzB = calonZ - 3.75f;
        if (dxB * dxB + dzB * dzB < 0.52f * 0.52f) return true;
        return false;
    }

    // Objek di atas meja L (botol, gelas kopi, box donat, laptop)
    float r = ok.radiusIndikator;
    if (ok.jenis == 3) {
        // Laptop di lengan depan meja L
        if (calonX < -2.85f || calonX > -0.58f) return true;
        if (calonZ <  5.05f || calonZ >  5.45f) return true;
    } else {
        // Botol, gelas kopi, box donat di lengan kanan meja L
        if (calonX < -1.04f || calonX > -0.58f) return true;
        if (calonZ <  2.25f || calonZ >  5.45f) return true;
    }

    // Tabrakan dengan Mesin Kopi Espresso di (-0.82, 2.75)
    float dxM = calonX - (-0.82f);
    float dzM = calonZ - 2.75f;
    float minM = r + 0.28f;
    if (dxM * dxM + dzM * dzM < minM * minM) return true;

    // Tabrakan antar sesama objek di atas meja L
    for (size_t i = 0; i < daftarObjekKasir.size(); i++) {
        if ((int)i == idx) continue;
        if (daftarObjekKasir[i].jenis == 4) continue; // lewati Kursi Kasir (beda ketinggian)
        float dx = calonX - daftarObjekKasir[i].x;
        float dz = calonZ - daftarObjekKasir[i].z;
        float jarakMin = r + daftarObjekKasir[i].radiusIndikator;
        if (dx * dx + dz * dz < jarakMin * jarakMin) return true;
    }
    return false;
}

// [DIBUAT OLEH: NESYA] Mengecek apakah perabot indeks 'idx' menabrak rintangan jika pindah ke (calonX, calonZ)
bool cekTabrakanPerabot(int idx, float calonX, float calonZ) {
    float r = daftarPerabot[idx].radiusTabrak;

    // 1. Batas dinding dalam toko (termasuk margin tiang tulangan)
    if (calonX - r < -2.92f || calonX + r > 2.92f) return true;
    if (calonZ - r < -5.75f || calonZ + r > 5.75f) return true;

    // 2. Dua Bangku Balok Statis: (a) kanan segmen #belikopibarukamu & (b) belakang bawah kisi-kisi
    if (cekTabrakKotak(calonX, calonZ, r,  2.52f,  3.20f, -2.95f,  0.00f)) return true;
    if (cekTabrakKotak(calonX, calonZ, r, -2.98f,  1.95f, -6.00f, -5.32f)) return true;

    // 3. Kotak Ruang Kasir (kiri depan)
    if (cekTabrakKotak(calonX, calonZ, r, -3.20f, -0.32f, 1.82f, 5.80f)) return true;

    // 4. Pot bunga & ember siram di depan kasir
    if (cekTabrakKotak(calonX, calonZ, r, -0.32f, 0.56f, 1.92f, 2.48f)) return true;

    // 5. Tabrakan antar perabot pengunjung lainnya
    for (size_t i = 0; i < daftarPerabot.size(); i++) {
        if ((int)i == idx) continue;
        float dx = calonX - daftarPerabot[i].x;
        float dz = calonZ - daftarPerabot[i].z;
        float jarakMin = r + daftarPerabot[i].radiusTabrak + 0.04f;
        if (dx * dx + dz * dz < jarakMin * jarakMin) {
            return true;
        }
    }
    return false;
}

// [DIBUAT OLEH: BERSAMA / UTILITAS TIM] Deteksi tabrakan untuk kamera manusia (POV 2)
bool cekTabrakanManusia(float calonX, float calonZ) {
    float r = 0.28f;

    // 1. Batas luar dinding kiri, kanan, belakang
    if (calonX - r < -2.95f || calonX + r > 2.95f) return true;
    if (calonZ - r < -5.75f) return true;
    // Batas depan (rolling door & area interior)
    if (calonZ + r > 5.75f) return true;

    // 2. Dua Bangku Balok Statis: (a) kanan segmen #belikopibarukamu & (b) belakang bawah kisi-kisi
    if (cekTabrakKotak(calonX, calonZ, r,  2.52f,  3.20f, -2.95f,  0.00f)) return true;
    if (cekTabrakKotak(calonX, calonZ, r, -2.98f,  1.95f, -6.00f, -5.32f)) return true;

    // 3. Dinding ruang kasir (pintu geser mepet kiri di x = -3.05..-2.15 bisa dilewati jika dibuka!)
    if (cekTabrakKotak(calonX, calonZ, r, -0.52f, -0.32f, 1.88f, 5.75f)) return true; // dinding kanan kasir
    if (cekTabrakKotak(calonX, calonZ, r, -3.20f, -0.32f, 5.55f, 5.80f)) return true; // dinding depan kasir
    if (cekTabrakKotak(calonX, calonZ, r, -2.18f, -0.32f, 1.84f, 2.00f)) return true; // dinding belakang kasir bagian kanan
    // Jika pintu geser masih tertutup, blokir celah pintu mepet kiri
    if (bukaanPintuKasir < 0.70f) {
        if (cekTabrakKotak(calonX, calonZ, r, -3.20f, -2.10f, 1.82f, 2.00f)) return true;
    }

    // 4. Meja L & barista di dalam ruang kasir
    if (cekTabrakKotak(calonX, calonZ, r, -3.10f, -0.50f, 4.92f, 5.65f)) return true; // lengan 1 meja L
    if (cekTabrakKotak(calonX, calonZ, r, -1.14f, -0.50f, 2.08f, 5.00f)) return true; // lengan 2 meja L
    if (cekTabrakKotak(calonX, calonZ, r, -1.90f, -1.35f, 3.45f, 4.05f)) return true; // barista

    // 5. Pot bunga & ember
    if (cekTabrakKotak(calonX, calonZ, r, -0.28f, 0.50f, 1.98f, 2.40f)) return true;

    // 6. Perabot pengunjung
    for (size_t i = 0; i < daftarPerabot.size(); i++) {
        float dx = calonX - daftarPerabot[i].x;
        float dz = calonZ - daftarPerabot[i].z;
        float jarakMin = r + daftarPerabot[i].radiusTabrak;
        if (dx * dx + dz * dz < jarakMin * jarakMin) return true;
    }
    return false;
}

// ============================================================================
// PANDUAN KONTROL DI CONSOLE TERMINAL (TIDAK DITAMPILKAN DI LAYAR OPENGL)
// ============================================================================

// [DIBUAT OLEH: BERSAMA / UTILITAS TIM] Mencetak panduan kontrol keyboard di console terminal
void cetakPanduanConsole() {
    cout << "\n================================================================" << endl;
    cout << "    MINIATUR INTERIOR TOKO BELIKOPI (LANTAI 1) - KONTROL KEYBOARD" << endl;
    cout << "================================================================" << endl;
    cout << "[KAMERA 2 POV]" << endl;
    cout << "  1              : POV 1 - Luar sudut kiri atas (dinding/atap transparan)" << endl;
    cout << "  2              : POV 2 - Manusia jalan-jalan di dalam toko" << endl;
    cout << "  Panah          : Putar kamera (POV 1) / Menoleh (POV 2)" << endl;
    cout << "  W / S / A / D  : Jalan maju/mundur/kiri/kanan (POV 2) / Geser fokus (POV 1)" << endl;
    cout << "  + / -          : Zoom masuk / keluar (POV 1)" << endl;
    cout << "\n[MEJA, KURSI & OBJEK KASIR]" << endl;
    cout << "  M              : Pindah mode pilihan (Objek LUAR <-> Objek DALAM KASIR)" << endl;
    cout << "  N / B          : Pilih objek berikutnya (Next) / sebelumnya (Back)" << endl;
    cout << "  I / K / J / L  : Geser objek terpilih (Maju / Mundur / Kiri / Kanan)" << endl;
    cout << "  Q / E          : Putar objek terpilih (Kiri / Kanan)" << endl;
    cout << "  (Catatan: 2 bangku balok kayu di sisi kanan & belakang bersifat statis/diam)" << endl;
    cout << "\n[INTERAKSI TOKO BELIKOPI]" << endl;
    cout << "  C              : Saklar SEMUA LAMPU nyala / mati bersamaan" << endl;
    cout << "  F              : Saklar SEMUA KIPAS nyala / mati (melambat realistis)" << endl;
    cout << "  R              : Buka / Tutup ROLLING DOOR depan" << endl;
    cout << "  P              : Buka / Tutup PINTU GESER ruang kasir (mepet kiri)" << endl;
    cout << "  O              : Buka / Tutup BOX DONAT di meja kasir" << endl;
    cout << "  G              : SIRAM BUNGA di depan kasir pakai ember (bunga membesar)" << endl;
    cout << "  H              : Tampilkan ulang panduan kontrol ini" << endl;
    cout << "  ESC            : Keluar program" << endl;
    cout << "================================================================\n" << endl;
    if (!daftarPerabot.empty()) {
        cout << "[PILIHAN AKTIF] -> " << daftarPerabot[indeksPilihan].nama << endl;
    }
}

// ============================================================================
// FUNGSI DISPLAY, RESHAPE, TIMER ANIMASI, DAN KONTROL KEYBOARD
// ============================================================================

// [DIBUAT OLEH: BERSAMA / INTEGRASI TIM] Fungsi render utama (menggabungkan bagian Dadang, Nesya, dan Ripa)
void display() {
    if (lampuNyala) {
        glClearColor(0.14f, 0.16f, 0.20f, 1.0f);
    } else {
        glClearColor(0.03f, 0.03f, 0.05f, 1.0f);
    }
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    // Hitung & pasang kamera sesuai POV aktif
    if (modeKamera == 1) {
        float radY = sudutOrbitY * PI / 180.0f;
        float radX = sudutOrbitX * PI / 180.0f;
        posisiKameraAktualX = targetX + jarakKamera * cos(radX) * sin(radY);
        posisiKameraAktualY = targetY + jarakKamera * sin(radX);
        posisiKameraAktualZ = targetZ + jarakKamera * cos(radX) * cos(radY);
        gluLookAt(posisiKameraAktualX, posisiKameraAktualY, posisiKameraAktualZ,
                  targetX, targetY, targetZ,
                  0.0f, 1.0f, 0.0f);
    } else {
        float radY = arahLihatY * PI / 180.0f;
        float radX = arahLihatX * PI / 180.0f;
        posisiKameraAktualX = posisiManusiaX;
        posisiKameraAktualY = posisiManusiaY;
        posisiKameraAktualZ = posisiManusiaZ;
        float lihatX = posisiManusiaX + cos(radX) * sin(radY);
        float lihatY = posisiManusiaY + sin(radX);
        float lihatZ = posisiManusiaZ + cos(radX) * cos(radY);
        gluLookAt(posisiManusiaX, posisiManusiaY, posisiManusiaZ,
                  lihatX, lihatY, lihatZ,
                  0.0f, 1.0f, 0.0f);
    }

    // Pasang pencahayaan realistis setelah kamera aktif agar posisi cahaya tetap di dunia 3D
    aturPencahayaanRealistis();

    // 1. Gambar semua objek SOLID (padat) terlebih dahulu
    gambarLantai();
    gambarSemuaTiangTulangan();
    gambarDindingDanAtap(true);
    gambarNeonBelikopi();
    gambarSemuaLampuPlafon();
    gambarSemuaKipasAngin();
    gambarRuangKasir();
    gambarBungaDanEmber();
    gambarBangkuPanjangStatis();
    gambarSemuaPerabotPengunjung();

    // 2. Gambar kaca jendela kasir + dinding/atap yang TRANSPARAN terakhir agar isi di dalam terlihat jernih
    gambarKacaDanAtapKasirTransparan();
    gambarDindingDanAtap(false);

    glutSwapBuffers();
}

// [DIBUAT OLEH: BERSAMA / INTEGRASI TIM] Mengatur rasio proyeksi saat ukuran jendela diubah
void reshape(int w, int h) {
    if (h == 0) h = 1;
    float rasio = (float)w / (float)h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(48.0f, rasio, 0.1f, 80.0f);
    glMatrixMode(GL_MODELVIEW);
}

// [DIBUAT OLEH: BERSAMA / INTEGRASI TIM] Timer 60 FPS (animasi kipas Nesya, rolling door Dadang, pintu/donat/bunga Ripa)
void timer(int value) {
    // 1. Animasi kipas angin dengan inersia + gerakan tengok kiri-kanan (osilasi)
    if (kipasNyala) {
        if (kecepatanKipas < KECEPATAN_KIPAS_MAKS) {
            kecepatanKipas += 0.35f;
            if (kecepatanKipas > KECEPATAN_KIPAS_MAKS) kecepatanKipas = KECEPATAN_KIPAS_MAKS;
        }
    } else {
        if (kecepatanKipas > 0.0f) {
            kecepatanKipas *= 0.975f; // perlambatan alami (gesekan udara/poros)
            kecepatanKipas -= 0.03f;
            if (kecepatanKipas < 0.0f) kecepatanKipas = 0.0f;
        }
    }
    sudutBalingKipas += kecepatanKipas;
    if (sudutBalingKipas >= 360.0f) sudutBalingKipas -= 360.0f;
    // Laju tengok kiri-kanan ikut melambat sampai berhenti saat kipas dimatikan
    faseTengokKipas += 0.024f * (kecepatanKipas / KECEPATAN_KIPAS_MAKS);

    // 2. Animasi Rolling Door buka/tutup
    float targetRolling = rollingDoorTerbuka ? 1.0f : 0.0f;
    if (bukaanRollingDoor < targetRolling) {
        bukaanRollingDoor += 0.025f;
        if (bukaanRollingDoor > 1.0f) bukaanRollingDoor = 1.0f;
    } else if (bukaanRollingDoor > targetRolling) {
        bukaanRollingDoor -= 0.025f;
        if (bukaanRollingDoor < 0.0f) bukaanRollingDoor = 0.0f;
    }

    // 3. Animasi Pintu Geser Ruang Kasir
    float targetPintu = pintuKasirTerbuka ? 1.0f : 0.0f;
    if (bukaanPintuKasir < targetPintu) {
        bukaanPintuKasir += 0.04f;
        if (bukaanPintuKasir > 1.0f) bukaanPintuKasir = 1.0f;
    } else if (bukaanPintuKasir > targetPintu) {
        bukaanPintuKasir -= 0.04f;
        if (bukaanPintuKasir < 0.0f) bukaanPintuKasir = 0.0f;
    }

    // 4. Animasi Tutup Box Donat
    float targetDonat = boxDonatTerbuka ? 105.0f : 0.0f;
    if (sudutTutupDonat < targetDonat) {
        sudutTutupDonat += 4.0f;
        if (sudutTutupDonat > targetDonat) sudutTutupDonat = targetDonat;
    } else if (sudutTutupDonat > targetDonat) {
        sudutTutupDonat -= 4.0f;
        if (sudutTutupDonat < targetDonat) sudutTutupDonat = targetDonat;
    }

    // 5. Animasi Ember Menyiram & Pertumbuhan Bunga sampai batas maksimal
    if (sedangMenyiram) {
        waktuSiram += 0.018f;
        if (waktuSiram >= 0.25f && waktuSiram <= 0.78f) {
            if (skalaBunga < SKALA_BUNGA_MAKS) {
                skalaBunga += 0.008f;
                if (skalaBunga > SKALA_BUNGA_MAKS) skalaBunga = SKALA_BUNGA_MAKS;
            }
        }
        if (waktuSiram >= 1.0f) {
            waktuSiram = 0.0f;
            sedangMenyiram = false;
            cout << "[BUNGA] Selesai disiram! Ukuran tanaman sekarang: "
                 << (int)((skalaBunga - SKALA_BUNGA_MIN) / (SKALA_BUNGA_MAKS - SKALA_BUNGA_MIN) * 100.0f)
                 << "% dari tinggi maksimal." << endl;
        }
    }

    // 6. Putaran indikator pilihan perabot
    sudutIndikator += 3.0f;
    if (sudutIndikator >= 360.0f) sudutIndikator -= 360.0f;

    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}

// [DIBUAT OLEH: BERSAMA / INTEGRASI TIM] Kontrol keyboard utama (kamera, perabot Nesya, kasir Ripa, lampu & rolling door Dadang)
void keyboard(unsigned char key, int x, int y) {
    float langkahJalan = 0.18f;
    float langkahGeser = 0.14f;

    switch (key) {
        // --- Ganti Mode POV Kamera ---
        case '1':
            modeKamera = 1;
            cout << "[KAMERA] POV 1 Aktif (Luar Sudut Kiri Atas + Dinding/Atap Transparan)" << endl;
            break;
        case '2':
            modeKamera = 2;
            cout << "[KAMERA] POV 2 Aktif (Manusia Jalan-Jalan di Dalam Toko)" << endl;
            break;

        // --- Zoom POV 1 ---
        case '+':
        case '=':
            if (modeKamera == 1 && jarakKamera > 4.5f) jarakKamera -= 0.5f;
            break;
        case '-':
        case '_':
            if (modeKamera == 1 && jarakKamera < 24.0f) jarakKamera += 0.5f;
            break;

        // --- Gerak Kamera (WASD) hanya aktif di POV 2 agar kopi shop tidak ikut tergeser di POV 1 ---
        case 'w': case 'W':
            if (modeKamera == 2) {
                float rad = arahLihatY * PI / 180.0f;
                float nx = posisiManusiaX + sin(rad) * langkahJalan;
                float nz = posisiManusiaZ + cos(rad) * langkahJalan;
                if (!cekTabrakanManusia(nx, nz)) { posisiManusiaX = nx; posisiManusiaZ = nz; }
            }
            break;
        case 's': case 'S':
            if (modeKamera == 2) {
                float rad = arahLihatY * PI / 180.0f;
                float nx = posisiManusiaX - sin(rad) * langkahJalan;
                float nz = posisiManusiaZ - cos(rad) * langkahJalan;
                if (!cekTabrakanManusia(nx, nz)) { posisiManusiaX = nx; posisiManusiaZ = nz; }
            }
            break;
        case 'a': case 'A':
            if (modeKamera == 2) {
                float rad = (arahLihatY + 90.0f) * PI / 180.0f;
                float nx = posisiManusiaX + sin(rad) * langkahJalan;
                float nz = posisiManusiaZ + cos(rad) * langkahJalan;
                if (!cekTabrakanManusia(nx, nz)) { posisiManusiaX = nx; posisiManusiaZ = nz; }
            }
            break;
        case 'd': case 'D':
            if (modeKamera == 2) {
                float rad = (arahLihatY - 90.0f) * PI / 180.0f;
                float nx = posisiManusiaX + sin(rad) * langkahJalan;
                float nz = posisiManusiaZ + cos(rad) * langkahJalan;
                if (!cekTabrakanManusia(nx, nz)) { posisiManusiaX = nx; posisiManusiaZ = nz; }
            }
            break;

        // --- Pindah Mode Pilihan: Objek Luar <-> Objek Dalam Kasir (M) ---
        case 'm': case 'M':
            modePilihan = (modePilihan == 0) ? 1 : 0;
            if (modePilihan == 0) {
                cout << "[MODE LUAR] Memilih Meja & Kursi -> " << daftarPerabot[indeksPilihan].nama << endl;
            } else {
                cout << "[MODE KASIR] Memilih Objek Meja Kasir -> " << daftarObjekKasir[indeksKasir].nama << endl;
            }
            break;

        // --- Pilih Objek Next (N) / Prev (B) ---
        case 'n': case 'N':
            if (modePilihan == 0) {
                indeksPilihan = (indeksPilihan + 1) % (int)daftarPerabot.size();
                cout << "[PILIHAN LUAR] -> (" << (indeksPilihan + 1) << "/" << daftarPerabot.size()
                     << ") " << daftarPerabot[indeksPilihan].nama << endl;
            } else {
                indeksKasir = (indeksKasir + 1) % (int)daftarObjekKasir.size();
                cout << "[PILIHAN KASIR] -> (" << (indeksKasir + 1) << "/" << daftarObjekKasir.size()
                     << ") " << daftarObjekKasir[indeksKasir].nama << endl;
            }
            break;
        case 'b': case 'B':
            if (modePilihan == 0) {
                indeksPilihan = (indeksPilihan - 1 + (int)daftarPerabot.size()) % (int)daftarPerabot.size();
                cout << "[PILIHAN LUAR] -> (" << (indeksPilihan + 1) << "/" << daftarPerabot.size()
                     << ") " << daftarPerabot[indeksPilihan].nama << endl;
            } else {
                indeksKasir = (indeksKasir - 1 + (int)daftarObjekKasir.size()) % (int)daftarObjekKasir.size();
                cout << "[PILIHAN KASIR] -> (" << (indeksKasir + 1) << "/" << daftarObjekKasir.size()
                     << ") " << daftarObjekKasir[indeksKasir].nama << endl;
            }
            break;

        // --- Geser Objek Terpilih (I/K/J/L) dengan Collision ---
        case 'i': case 'I': {
            if (modePilihan == 0) {
                float nx = daftarPerabot[indeksPilihan].x;
                float nz = daftarPerabot[indeksPilihan].z - langkahGeser;
                if (!cekTabrakanPerabot(indeksPilihan, nx, nz)) daftarPerabot[indeksPilihan].z = nz;
            } else {
                float nx = daftarObjekKasir[indeksKasir].x;
                float nz = daftarObjekKasir[indeksKasir].z - 0.08f;
                if (!cekTabrakanObjekKasir(indeksKasir, nx, nz)) daftarObjekKasir[indeksKasir].z = nz;
            }
            break;
        }
        case 'k': case 'K': {
            if (modePilihan == 0) {
                float nx = daftarPerabot[indeksPilihan].x;
                float nz = daftarPerabot[indeksPilihan].z + langkahGeser;
                if (!cekTabrakanPerabot(indeksPilihan, nx, nz)) daftarPerabot[indeksPilihan].z = nz;
            } else {
                float nx = daftarObjekKasir[indeksKasir].x;
                float nz = daftarObjekKasir[indeksKasir].z + 0.08f;
                if (!cekTabrakanObjekKasir(indeksKasir, nx, nz)) daftarObjekKasir[indeksKasir].z = nz;
            }
            break;
        }
        case 'j': case 'J': {
            if (modePilihan == 0) {
                float nx = daftarPerabot[indeksPilihan].x - langkahGeser;
                float nz = daftarPerabot[indeksPilihan].z;
                if (!cekTabrakanPerabot(indeksPilihan, nx, nz)) daftarPerabot[indeksPilihan].x = nx;
            } else {
                float nx = daftarObjekKasir[indeksKasir].x - 0.08f;
                float nz = daftarObjekKasir[indeksKasir].z;
                if (!cekTabrakanObjekKasir(indeksKasir, nx, nz)) daftarObjekKasir[indeksKasir].x = nx;
            }
            break;
        }
        case 'l': case 'L': {
            if (modePilihan == 0) {
                float nx = daftarPerabot[indeksPilihan].x + langkahGeser;
                float nz = daftarPerabot[indeksPilihan].z;
                if (!cekTabrakanPerabot(indeksPilihan, nx, nz)) daftarPerabot[indeksPilihan].x = nx;
            } else {
                float nx = daftarObjekKasir[indeksKasir].x + 0.08f;
                float nz = daftarObjekKasir[indeksKasir].z;
                if (!cekTabrakanObjekKasir(indeksKasir, nx, nz)) daftarObjekKasir[indeksKasir].x = nx;
            }
            break;
        }

        // --- Putar Objek Terpilih (Q/E) ---
        case 'q': case 'Q':
            if (modePilihan == 0) daftarPerabot[indeksPilihan].rotasiY += 10.0f;
            else                  daftarObjekKasir[indeksKasir].rotasiY += 10.0f;
            break;
        case 'e': case 'E':
            if (modePilihan == 0) daftarPerabot[indeksPilihan].rotasiY -= 10.0f;
            else                  daftarObjekKasir[indeksKasir].rotasiY -= 10.0f;
            break;

        // --- Kontrol Lampu, Kipas, Rolling Door, Pintu Geser, Box Donat, Siram Bunga ---
        case 'c': case 'C':
            lampuNyala = !lampuNyala;
            cout << "[LAMPU] Semua lampu " << (lampuNyala ? "MENYALA" : "MATI") << endl;
            break;
        case 'f': case 'F':
            kipasNyala = !kipasNyala;
            cout << "[KIPAS] Semua kipas " << (kipasNyala ? "DINYALAKAN" : "DIMATIKAN (melambat pelan...)") << endl;
            break;
        case 'r': case 'R':
            rollingDoorTerbuka = !rollingDoorTerbuka;
            cout << "[ROLLING DOOR] " << (rollingDoorTerbuka ? "Membuka ke kanan-kiri" : "Menutup ke tengah") << endl;
            break;
        case 'p': case 'P':
            pintuKasirTerbuka = !pintuKasirTerbuka;
            cout << "[PINTU KASIR] Pintu geser " << (pintuKasirTerbuka ? "DIBUKA" : "DITUTUP") << endl;
            break;
        case 'o': case 'O':
            boxDonatTerbuka = !boxDonatTerbuka;
            cout << "[BOX DONAT] Tutup box donat " << (boxDonatTerbuka ? "DIBUKA" : "DITUTUP") << endl;
            break;
        case 'g': case 'G':
            if (!sedangMenyiram) {
                sedangMenyiram = true;
                waktuSiram = 0.0f;
                if (skalaBunga >= SKALA_BUNGA_MAKS) {
                    cout << "[BUNGA] Menyiram bunga (sudah mencapai ukuran maksimal yang wajar)." << endl;
                } else {
                    cout << "[BUNGA] Menyiram bunga dengan ember... tanaman mulai tumbuh membesar!" << endl;
                }
            }
            break;
        case 'h': case 'H':
            cetakPanduanConsole();
            break;
        case 27: // ESC
            exit(0);
            break;
    }
    glutPostRedisplay();
}

// [DIBUAT OLEH: BERSAMA / INTEGRASI TIM] Kontrol tombol panah untuk putar kamera POV 1 / menoleh POV 2
void specialKeys(int key, int x, int y) {
    if (modeKamera == 1) {
        if (key == GLUT_KEY_LEFT)  sudutOrbitY -= 5.0f;
        if (key == GLUT_KEY_RIGHT) sudutOrbitY += 5.0f;
        if (key == GLUT_KEY_UP && sudutOrbitX < 80.0f)    sudutOrbitX += 4.0f;
        if (key == GLUT_KEY_DOWN && sudutOrbitX > 5.0f)   sudutOrbitX -= 4.0f;
    } else {
        if (key == GLUT_KEY_LEFT)  arahLihatY += 5.0f;
        if (key == GLUT_KEY_RIGHT) arahLihatY -= 5.0f;
        if (key == GLUT_KEY_UP && arahLihatX < 55.0f)     arahLihatX += 4.0f;
        if (key == GLUT_KEY_DOWN && arahLihatX > -45.0f)  arahLihatX -= 4.0f;
    }
    glutPostRedisplay();
}

// ============================================================================
// INISIALISASI OPENGL & FUNGSI MAIN
// ============================================================================

// [DIBUAT OLEH: BERSAMA / INTEGRASI TIM] Inisialisasi OpenGL, tekstur, model OBJ, & objek awal
void init() {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_NORMALIZE);
    glEnable(GL_LIGHTING);
    glShadeModel(GL_SMOOTH);

    // Aktifkan anti-aliasing & kehalusan garis agar tepi miring tidak patah-patah
    glEnable(GL_MULTISAMPLE);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);

    // Siapkan quadric untuk silinder
    quadSilinder = gluNewQuadric();
    gluQuadricNormals(quadSilinder, GLU_SMOOTH);

    // Muat semua tekstur dari folder assets/tekstur/
    texLantaiKeramik       = muatTekstur("assets/tekstur/lantai_keramik.png");
    texKeramikKasir        = muatTekstur("assets/tekstur/keramik_kasir.png");
    texDindingHashtag      = muatTekstur("assets/tekstur/dinding_kanan_hashtag.png");
    texDindingKiriBelikopi = muatTekstur("assets/tekstur/dinding_kiri_belikopi.png");
    texDindingBelakang     = muatTekstur("assets/tekstur/dinding_belakang_panel.png");
    texSignBelikopi    = muatTekstur("assets/tekstur/sign_belikopi.png");
    texKayuTerang      = muatTekstur("assets/tekstur/kayu_terang.png");
    texKayuGelap       = muatTekstur("assets/tekstur/kayu_gelap.png");
    texRollingDoor         = muatTekstur("assets/tekstur/rolling_door.png");
    texPintuKasirPutih     = muatTekstur("assets/tekstur/pintu_kasir_putih.png");
    texLayarPOS            = muatTekstur("assets/tekstur/layar_pos.png");
    texStikerPesan         = muatTekstur("assets/tekstur/stiker_pesan.png");
    texStikerAmbil         = muatTekstur("assets/tekstur/stiker_ambil.png");
    texNeonBelikopi        = muatTekstur("assets/tekstur/neon_belikopi.png");

    // Muat model 3D kompleks (.OBJ + .MTL) dari folder assets/model/
    modelBarista     = muatModelOBJ("assets/model/barista.obj",     "assets/model/barista.mtl");
    modelMesinKopi   = muatModelOBJ("assets/model/mesin_kopi.obj",  "assets/model/mesin_kopi.mtl");
    modelBunga       = muatModelOBJ("assets/model/bunga.obj",       "assets/model/bunga.mtl");
    modelPengunjung1 = muatModelOBJ("assets/model/pengunjung1.obj", "assets/model/pengunjung1.mtl");
    modelPengunjung2 = muatModelOBJ("assets/model/pengunjung2.obj", "assets/model/pengunjung2.mtl");

    // Siapkan posisi awal meja & kursi pengunjung
    inisialisasiPerabot();
    cetakPanduanConsole();
}

// [DIBUAT OLEH: BERSAMA / INTEGRASI TIM] Titik masuk utama program OpenGL GLUT
int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH | GLUT_MULTISAMPLE);
    glutInitWindowSize(1100, 700);
    glutInitWindowPosition(100, 50);
    glutCreateWindow("Tugas Akhir Grafik Komputer - Miniatur Interior Belikopi");

    init();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);
    glutTimerFunc(16, timer, 0);

    glutMainLoop();
    return 0;
}
