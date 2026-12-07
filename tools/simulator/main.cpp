// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <chrono>
#include <stdexcept>
#include "../../ArcReactor/ArcReactor.ino"

void save(const std::filesystem::path& path) {
    std::ofstream out(path,std::ios::binary);
    out << "P6\n135 240\n255\n";
    for(uint16_t c:M5.Display.pixels) {
        const char rgb[]={char(((c>>11)&31)*255/31),char(((c>>5)&63)*255/63),char((c&31)*255/31)};
        out.write(rgb,3);
    }
    if(!out) throw std::runtime_error("Cannot write frame");
}
int main(int argc,char** argv) {
    try {
        const std::filesystem::path dir=argc>1?argv[1]:"build/frames";
        std::filesystem::create_directories(dir);
        setup();
        if(!ready) throw std::runtime_error("Renderer allocation failed");
        const auto start=std::chrono::steady_clock::now();
        for(int i=0;i<180;++i) {
            simMillis=uint32_t(i*40);
            loop();
            if(i<150) {
                std::ostringstream name;
                name<<"frame-"<<std::setfill('0')<<std::setw(3)<<i<<".ppm";
                save(dir/name.str());
            }
            if(i==32) save(dir/"reactor.ppm");
        }
        M5.BtnA.pending=true; simMillis=8000; loop();
        M5.BtnA.pending=false; simMillis=8900; loop(); save(dir/"surge.ppm");
        M5.BtnB.pending=true; simMillis=10000; loop(); save(dir/"quiet.ppm");
        if(!reactor.quiet() || M5.Display.frames!=183 || !M5.Display.swap)
            throw std::runtime_error("Sketch integration failed");
        const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();
        std::cout<<"Rendered real sketch: "<<M5.Display.frames<<" frames in "<<ms<<" ms (includes file output).\n";
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
