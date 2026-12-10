#include "mw_car_frontend_environment.h"
bool mw_car_frontend_environment(uint32_t garage_type,MwCarFrontendEnvironment *out)
{
    if(!out||garage_type<1||garage_type>5)return false;
    static const MwCarFrontendEnvironment bindings[5]={
        {1,0x45af4da7u,"QRACE","QRACE_CARSELECTENVMAP","car-lighting/frontend-env/45af4da7.t3x","FRONTEND\\PLATFORMS\\PLATFORMCRIB.BIN"},
        {2,0xf71430edu,"CAREER","CAREER_CARSELECTENVMAP","car-lighting/frontend-env/f71430ed.t3x","FRONTEND\\PLATFORMS\\CAREER_SAFEHOUSE.BIN"},
        {3,0xf17fe458u,"CSHOP","CSHOP_CARSELECTENVMAP","car-lighting/frontend-env/f17fe458.t3x","FRONTEND\\PLATFORMS\\CUSTOMIZATION_SHOP.BIN"},
        {4,0xf17fe458u,"CSHOP","CSHOP_CARSELECTENVMAP","car-lighting/frontend-env/f17fe458.t3x","FRONTEND\\PLATFORMS\\CUSTOMIZATION_SHOP_BACKROOM.BIN"},
        {5,0x3f9e1600u,"CARLOT","CARLOT_CARSELECTENVMAP","car-lighting/frontend-env/3f9e1600.t3x","FRONTEND\\PLATFORMS\\CAR_LOT.BIN"}
    };
    *out=bindings[garage_type-1];return true;
}
