#ifndef ISO_NODES_H
#define ISO_NODES_H
#include "dvm_embed.h"
#include "levels.h"

// Trusted compiler output only. IDs are scoped to one exported scene.
// Table indices are resolved at export time, never stored in a script field.
typedef struct {
    uint16_t scene,id,index,code,count,refs,events,reserved;
    int32_t value[16];
    char path[128];
} NodeRecord;
typedef struct {
    char source[128];
    uint32_t length;
    char *bytes;
    dvm_program *program;
} NodeCode;
typedef struct NodeActor NodeActor;
typedef int (*NodeHost)(NodeActor *,int,int,int);
struct NodeActor {
    NodeRecord *record;
    dvm_instance *vm;
    NodeHost host;
    unsigned generation;
    int busy,failed;
};
typedef struct {
    NodeRecord *rows;
    NodeCode *code;
    unsigned count,programs,generation,live,failed;
} NodeBank;
static NodeBank nodes;
static const dvm_binding nodeBindings[]={{"actor_io",40},{"actor_read",41},{"actor_wait",42}};

static int nodeTarget(Level *l,int id){
    for(int j=0;j<l->info.count;j++){
        Marker *m=l->items+j;
        if(m->kind==LV_BOX && m->a && m->d==id)return j;
    }
    return -1;
}
static int nodeResolve(NodeActor *a,Level *l,int handle){
    if(!a->vm||a->failed||a->generation!=nodes.generation||
       ((unsigned)handle>>15)!=a->generation||l->info.id!=a->record->scene)return -1;
    unsigned id=handle&32767;
    for(int i=0;i<a->record->count;i++)
        if((a->record->refs & (1u<<i)) && a->record->value[i]==id)return nodeTarget(l,id);
    return -1;
}
static void nodeReleaseCode(void){
    if(nodes.live)return;
    for(unsigned i=0;i<nodes.programs;i++){
        dvm_program_release(nodes.code[i].program);
        nodes.code[i].program=NULL;
    }
}
static void nodeClose(void){
    if(nodes.live)return;
    if(nodes.code){
        nodeReleaseCode();
        for(unsigned i=0;i<nodes.programs;i++)free(nodes.code[i].bytes);
    }
    free(nodes.code);free(nodes.rows);
    unsigned gen=nodes.generation;
    memset(&nodes,0,sizeof nodes);nodes.generation=gen;
}
static int nodeRead(FILE *f){
    uint32_t sum=2166136261u,expected;
    struct {char magic[4];uint32_t level;uint16_t count,programs;} h;
    if(!readLevelBytes(f,&h,12,&sum)||memcmp(h.magic,"DNC1",4)||h.level!=levelChecksum||
       h.count>2048||h.programs>64||sizeof(NodeRecord)!=208)return 0;
    nodes.count=h.count;nodes.programs=h.programs;
    nodes.rows=calloc(h.count+1,sizeof(NodeRecord));
    nodes.code=calloc(h.programs+1,sizeof(NodeCode));
    if(!nodes.rows||!nodes.code)return 0;
    for(int i=0;i<h.count;i++){
        NodeRecord *r=nodes.rows+i;
        if(!readLevelBytes(f,r,sizeof *r,&sum)||r->path[127]||r->code>=h.programs||
           !r->id||r->id>32767||r->count>16||(r->refs>>r->count)||r->events!=7)return 0;
        Level *l=lookupLevel(r->scene);
        if(!l||r->index>=l->info.count||l->items[r->index].kind!=LV_NPC)return 0;
        for(int j=0;j<i;j++)if(nodes.rows[j].scene==r->scene &&
            (nodes.rows[j].id==r->id||nodes.rows[j].index==r->index))return 0;
        for(int j=0;j<r->count;j++)if((r->refs>>j)&1){
            if(r->value[j]<1||nodeTarget(l,r->value[j])<0)return 0;
        }
    }
    unsigned total=0;
    for(int i=0;i<h.programs;i++){
        NodeCode *c=nodes.code+i;
        if(!readLevelBytes(f,c->source,128,&sum)||c->source[127]||
           !readLevelBytes(f,&c->length,4,&sum)||!c->length||c->length>524288||
           (total+=c->length)>4194304)return 0;
        c->bytes=malloc(c->length);
        if(!c->bytes||!readLevelBytes(f,c->bytes,c->length,&sum))return 0;
    }
    return fread(&expected,4,1,f)==1 && expected==sum && fgetc(f)==EOF && !ferror(f);
}
static int nodeLoad(const char *path){
    if(nodes.live)return 0;
    nodeClose();
    FILE *f=fopen(path,"rb");
    if(!f)return 0;
    int ok=nodeRead(f);
    fclose(f);
    if(!ok)nodeClose();
    return ok;
}
static dvm_action nodeCallback(void *user,int slot,int op,int b,int c,int *out){
    NodeActor *a=user;
    if(slot==42)return DVM_SUSPEND;
    if(slot==41){
        if((unsigned)op>=a->record->count)return DVM_REJECT;
        *out=a->record->value[op];
        if(a->record->refs&(1<<op))*out|=a->generation<<15;
    }else if(slot==40){
        *out=a->host(a,op,b,c);
        if(*out<0)return DVM_REJECT;
    }else return DVM_REJECT;
    return DVM_CONTINUE;
}
static int nodeEvent(NodeActor *a,int event){
    if(!a->vm||a->failed||a->busy||a->generation!=nodes.generation)return 0;
    if(event>=0 && (event>2 || !(a->record->events&(1<<event))))return 0;
    a->busy=1;
    dvm_result status=dvm_resume(a->vm,event,20000,10000);
    a->busy=0;
    if(status==(event==-1?DVM_DONE:DVM_FRAME))return 1;
    fprintf(stderr,"%s (%s) event %d: %s\n",a->record->path,nodes.code[a->record->code].source,event,dvm_last_error());
    a->failed=1;nodes.failed++;
    return 0;
}
static int nodeCreate(NodeActor *a,NodeRecord *r,NodeHost host){
    if(a->vm||!nodes.generation||!host)return 0;
    NodeCode *c=nodes.code+r->code;
    if(!c->program)c->program=dvm_program_load(c->bytes,c->length,nodeBindings,3);
    if(!c->program){fprintf(stderr,"%s (%s) %s\n",r->path,c->source,dvm_last_error());return 0;}
    *a=(NodeActor){r,NULL,host,nodes.generation,0,0};
    a->vm=dvm_instance_create(c->program,nodeCallback,a);
    if(!a->vm)return 0;
    nodes.live++;
    return nodeEvent(a,-2);
}
static void nodeDestroy(NodeActor *a){
    if(!a->vm||a->busy)return;
    if(!a->failed)nodeEvent(a,-1);
    dvm_instance_destroy(a->vm);
    memset(a,0,sizeof *a);
    nodes.live--;
}
static int nodeNextScene(void){
    if(nodes.live||nodes.generation==65535)return 0;
    nodeReleaseCode();nodes.generation++;
    return 1;
}
#endif
