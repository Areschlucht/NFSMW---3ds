#include "mw_body_object_grid.h"
#include <math.h>
#include <string.h>
void mw_body_object_grid_init(MwBodyObjectGrid *grid){
 if(!grid)return;
 memset(grid,0,sizeof(*grid));grid->heads[0]=grid->heads[1]=-1;
 for(unsigned k=0;k<MW_BODY_OBJECT_GRID_CAPACITY*4;k++)grid->nodes[k].previous=grid->nodes[k].next=-1;
 grid->initialized=true;
}
static void unlink_node(MwBodyObjectGrid *g,int16_t n,unsigned axis){
 MwBodyObjectGridNode *p=g->nodes+n;
 if(p->previous>=0)g->nodes[p->previous].next=p->next;else g->heads[axis]=p->next;
 if(p->next>=0)g->nodes[p->next].previous=p->previous;
 p->previous=p->next=-1;
}
static void insert_after(MwBodyObjectGrid *g,int16_t n,int16_t before,unsigned axis){
 MwBodyObjectGridNode *p=g->nodes+n;
 int16_t after=before<0?g->heads[axis]:g->nodes[before].next;
 p->previous=before;p->next=after;
 if(before>=0)g->nodes[before].next=n;else g->heads[axis]=n;
 if(after>=0)g->nodes[after].previous=n;
}
static void remove_slot(MwBodyObjectGrid *g,unsigned index){
 if(!g->slots[index].registered)return;
 for(unsigned k=0;k<4;k++)unlink_node(g,(int16_t)(index*4+k),k/2);
 memset(g->slots+index,0,sizeof(g->slots[index]));
}
static void add_node(MwBodyObjectGrid *g,int16_t n,unsigned axis,float value){
 g->nodes[n].value=g->nodes[n].previous_value=value;
 int16_t previous=-1,at=g->heads[axis];
 while(at>=0&&g->nodes[at].value<value){previous=at;at=g->nodes[at].next;}
 insert_after(g,n,previous,axis);
}
int mw_body_object_grid_register(MwBodyObjectGrid *g,uint8_t index,
 MwBodyObjectOwner *owner,const MwBodyObjectActor *actor,const float position[3],float radius){
 if(!g||!g->initialized||index>=MW_BODY_OBJECT_GRID_CAPACITY||!owner||!actor||!position||
 !isfinite(position[0])||!isfinite(position[2])||!isfinite(radius)||radius<0||g->slots[index].registered)return -1;
 float values[4]={position[0]-radius,position[0]+radius,position[2]-radius,position[2]+radius};
 for(unsigned k=0;k<4;k++)if(!isfinite(values[k]))return -1;
 for(unsigned k=0;k<4;k++)add_node(g,(int16_t)(index*4+k),k/2,values[k]);
 g->slots[index]=(MwBodyObjectGridSlot){owner,actor,owner->entity_id,true};return 0;
}
static void sort_axis(MwBodyObjectGrid *g,unsigned axis){
 int16_t at=g->heads[axis];
 while(at>=0){
  MwBodyObjectGridNode *node=g->nodes+at;int16_t original_next=node->next;
  node->previous_value=node->value;
  int16_t stop=node->previous,last=-1;
  while(stop>=0&&node->value<g->nodes[stop].previous_value){last=stop;stop=g->nodes[stop].previous;}
  if(last>=0){unlink_node(g,at,axis);insert_after(g,at,stop,axis);}
  else {
   stop=node->next;last=-1;
   while(stop>=0&&node->value>g->nodes[stop].previous_value){last=stop;stop=g->nodes[stop].next;}
   if(last>=0){unlink_node(g,at,axis);insert_after(g,at,last,axis);}
  }
  at=original_next;
 }
}
int mw_body_object_grid_update(MwBodyObjectGrid *grid,const MwBodyObjectGridBody *bodies,size_t count,
 MwBodyObjectGridPair *pairs,size_t capacity,MwBodyObjectGridResult *out){
 if(!grid||!grid->initialized||(!bodies&&count)||count>MW_BODY_OBJECT_GRID_CAPACITY||!out)return -1;
 bool seen[MW_BODY_OBJECT_GRID_CAPACITY]={0};
 for(size_t k=0;k<count;k++){
  const MwBodyObjectGridBody *v=bodies+k;
  if(v->source_index>=MW_BODY_OBJECT_GRID_CAPACITY||seen[v->source_index]||!v->owner||!v->owner->body||
   !v->owner->spec||!v->actor||!v->actor->geometry||v->owner->body->status>2||v->owner->body->flags>65535u||
   !isfinite(v->owner->body->position[0])||!isfinite(v->owner->body->position[2])||
   !isfinite(v->actor->geometry->primitive_radius)||v->actor->geometry->primitive_radius<0)return -1;
  seen[v->source_index]=true;
 }
 MwBodyObjectGrid trial=*grid;MwBodyObjectGridResult result={0};
 for(unsigned k=0;k<MW_BODY_OBJECT_GRID_CAPACITY;k++)if(!seen[k])remove_slot(&trial,k);
 for(size_t k=0;k<count;k++){
  const MwBodyObjectGridBody *v=bodies+k;unsigned slot=v->source_index;MwBodyObjectGridSlot *s=trial.slots+slot;
  bool enabled=v->actor->geometry->primitive_count!=0&&!v->owner->spec->no_object_collisions&&v->owner->body->status!=2;
  if(s->registered&&s->entity!=v->owner->entity_id)remove_slot(&trial,slot);
  if(!enabled){remove_slot(&trial,slot);continue;}
  float radius=v->actor->geometry->primitive_radius,x=v->owner->body->position[0],z=v->owner->body->position[2];
  float values[4]={x-radius,x+radius,z-radius,z+radius};
  for(unsigned j=0;j<4;j++)if(!isfinite(values[j]))return -1;
  if(!s->registered){
   for(unsigned j=0;j<4;j++)add_node(&trial,(int16_t)(slot*4+j),j/2,values[j]);
   s->registered=true;
  }else{
   for(unsigned j=0;j<4;j++)trial.nodes[slot*4+j].value=values[j];
   result.x_cost+=trial.nodes[slot*4].next!=(int16_t)(slot*4+1);
   result.z_cost+=trial.nodes[slot*4+2].next!=(int16_t)(slot*4+3);
  }
  s->owner=v->owner;s->actor=v->actor;s->entity=v->owner->entity_id;
 }
 sort_axis(&trial,0);sort_axis(&trial,1);result.x_axis=result.x_cost<result.z_cost;
 unsigned axis=result.x_axis?0u:1u,other=1u-axis;
 for(int16_t a=trial.heads[axis];a>=0;a=trial.nodes[a].next){
  if(a%2)continue;
  unsigned slot_a=(unsigned)a/4;int16_t end=(int16_t)(a+1);
  float low_a=trial.nodes[slot_a*4+other*2].value,high_a=trial.nodes[slot_a*4+other*2+1].value;
  for(int16_t b=trial.nodes[a].next;b>=0&&b!=end;b=trial.nodes[b].next){
   if(b%2)continue;
   unsigned slot_b=(unsigned)b/4;
   float low_b=trial.nodes[slot_b*4+other*2].value,high_b=trial.nodes[slot_b*4+other*2+1].value;
   if(low_b>high_a||high_b<low_a)continue;
   if(result.pairs>=capacity||!pairs)return -2;
   pairs[result.pairs++]=(MwBodyObjectGridPair){(uint8_t)slot_a,(uint8_t)slot_b};
  }
 }
 *grid=trial;
 for(size_t k=0;k<count;k++)bodies[k].owner->body->flags&=~12u;
 *out=result;return 0;
}
