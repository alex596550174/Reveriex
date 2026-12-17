/* 上传类别由共享层决定目录，未知类别不能落入壁纸目录。/ Shared routing owns category directories; unknown kinds must never land in wallpapers. */
#include "pn_upload.h"
#include "pn_orientation.h"
#include "pn_sd_layout.h"
#include <assert.h>
#include <string.h>
/* 显式安装方向不受当前屏幕影响。 / Explicit install layout is independent of the screen. */
static void test_orientation_routes(void){
    const pn_orientation_t saved = pn_ui_orientation();
    const pn_orientation_t landscape[] = {
        PN_ORIENT_LANDSCAPE_L, PN_ORIENT_LANDSCAPE_R
    };
    const struct {
        pn_upload_kind_t kind;
        const char *portrait;
        const char *landscape;
    } resources[] = {
        {PN_UPLOAD_WALLPAPER, "piconano/wallpapers/portrait", "piconano/wallpapers/landscape"},
        {PN_UPLOAD_BACKGROUND, "piconano/backgrounds/portrait", "piconano/backgrounds/landscape"},
        {PN_UPLOAD_MASK, "piconano/masks/portrait", "piconano/masks/landscape"}
    };

    for (size_t i = 0; i < sizeof landscape / sizeof landscape[0]; ++i) {
        pn_ui_set_orientation(landscape[i]);
        assert(!strcmp(pn_upload_directory(PN_UPLOAD_COVER), "piconano/covers"));
        for (size_t j = 0; j < sizeof resources / sizeof resources[0]; ++j) {
            assert(pn_upload_layout(resources[j].kind) == 2u);
            assert(!strcmp(pn_upload_directory(resources[j].kind), resources[j].landscape));
            assert(!strcmp(pn_upload_install_directory(resources[j].kind, 1u), resources[j].portrait));
        }
    }

    pn_ui_set_orientation(PN_ORIENT_PORTRAIT);
    for (size_t j = 0; j < sizeof resources / sizeof resources[0]; ++j) {
        assert(pn_upload_layout(resources[j].kind) == 1u);
        assert(!strcmp(pn_upload_directory(resources[j].kind), resources[j].portrait));
        assert(!strcmp(pn_upload_install_directory(resources[j].kind, 2u), resources[j].landscape));
    }
    pn_ui_set_orientation(saved);
}

int main(void){
    test_orientation_routes();
    assert(!strcmp(pn_upload_directory(PN_UPLOAD_BOOK),"piconano/books"));
    assert(!strcmp(pn_upload_directory(PN_UPLOAD_FONT),"piconano/fonts"));
    assert(!strcmp(pn_upload_directory(PN_UPLOAD_COVER),"piconano/covers"));
    assert(!strcmp(pn_upload_install_directory(PN_UPLOAD_MASK,0),"piconano/masks"));
    assert(!pn_upload_directory((pn_upload_kind_t)0));
    assert(PN_UPLOAD_BACKGROUND==5 && !strcmp(pn_upload_directory(PN_UPLOAD_BACKGROUND),"piconano/backgrounds/portrait"));
    assert(PN_UPLOAD_BANNER==6 && !strcmp(pn_upload_directory(PN_UPLOAD_BANNER),"piconano/banners"));
    assert(PN_UPLOAD_MASK==7 && !strcmp(pn_upload_directory(PN_UPLOAD_MASK),"piconano/masks/portrait"));
    assert(PN_UPLOAD_DICT==8 && !strcmp(pn_upload_directory(PN_UPLOAD_DICT),"piconano/dicts"));
    assert(!pn_upload_directory((pn_upload_kind_t)9));
    pn_upload_request_t image={.kind=PN_UPLOAD_BACKGROUND,.size=1024};image.id[0]=1;strcpy(image.name,"paper.png");assert(pn_upload_request_validate(&image)==PN_OK);
    memset(image.name,'a',160);strcpy(image.name+160,".png");assert(pn_upload_request_validate(&image)==PN_LIMIT);
    image.kind=PN_UPLOAD_BANNER;strcpy(image.name,"banner.png");assert(pn_upload_request_validate(&image)==PN_OK);
    memset(image.name,'b',148);strcpy(image.name+148,".png");assert(pn_upload_request_validate(&image)==PN_LIMIT);
    image.kind=PN_UPLOAD_MASK;strcpy(image.name,"mask.png");assert(pn_upload_request_validate(&image)==PN_OK);
    image.kind=PN_UPLOAD_DICT;strcpy(image.name,"oxford.ifo");assert(pn_upload_request_validate(&image)==PN_OK);
    strcpy(image.name,"oxford.idx");assert(pn_upload_request_validate(&image)==PN_OK);
    strcpy(image.name,"oxford.dict.dz");assert(pn_upload_request_validate(&image)==PN_OK);
    strcpy(image.name,"oxford.txt");assert(pn_upload_request_validate(&image)==PN_UNSUPPORTED);
    assert(!pn_upload_directory((pn_upload_kind_t)-1));
    assert(pn_sd_resource_path("/sdcard/piconano/fonts/a.ttf",PN_SD_FONTS));
    assert(!pn_sd_resource_path("/sdcard/fonts/a.ttf",PN_SD_FONTS));
    assert(!pn_sd_resource_path("/sdcard/piconano/fonts/../a.ttf",PN_SD_FONTS));
    assert(!pn_sd_resource_path("/sdcard/piconano/fonts-extra/a.ttf",PN_SD_FONTS));
    return 0;
}
