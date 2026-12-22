// Script-controlled camera sequences exercise the normal draw path.
static int sampleFrame(int op,int value){
    static uint32_t begin,bytes,batches,calls,vertices;
#ifdef STUDIO_METRICS
    static RenderMetrics samples[256];
    static unsigned meshCalls[256];
#endif
    static int variant,rows,changed,frustum,hidden,grid;
    static uint16_t reference[240][320];
    static const char *labels[]={"STREAM ES","RESIDENT ES","RESIDENT LOW","CPU DRAW","RESIDENT STILL","INDEXED FLAT","MERGED FLAT"};
    if(!compare&&!visibility)return -1;
    switch(op){
    case 0:
        if((unsigned)value>=7)return fault("comparison mode");
        variant=value;
        gpu=esOpen&&value!=3;layers.active=gpu&&value!=0;
        layers.meshPath=value==5?ISO_MESH_FLAT:value==6?ISO_MESH_MERGED:ISO_MESH_STANDARD;
        lightMode=value==2;detailReset();groundTheme=-1;
        break;
    case 1:begin=millis();rows=bytes=batches=calls=vertices=0;break;
    case 2:{
        IsoMeshCost cost=iso_gl_mesh_cost();
        if(layers.active){bytes+=layers.bytes;batches+=layers.draws;}
        if(gpu){calls+=cost.draws;vertices+=cost.vertices;}
#ifdef STUDIO_METRICS
        if(rows>=256)return fault("sample limit");
        renderMetrics.cache=iso_gl_cache_bytes();
        samples[rows]=renderMetrics;
        meshCalls[rows]=gpu?cost.draws:0;
#endif
        rows++;break;
    }
    case 3:{
        if(!rows)return fault("empty sample");
        int ms=(millis()-begin+rows/2)/rows;
        fprintf(stderr,"%s ms=%d B=%u batches=%u mesh_calls=%u vertices=%u\n",
            labels[variant],ms,bytes/rows,batches/rows,calls/rows,vertices/rows);
#ifdef STUDIO_METRICS
        for(int i=0;i<rows;i++){
            RenderMetrics m=samples[i];
            fprintf(stderr,"render mode=%d frame=%d active=%s draw_us=%u output_us=%u meshes=%u gl_mesh_calls=%u upload=%u swaps=%u reads=%u cache=%u transform_us=%u indices_us=%u flush_us=%u driver_us=%u\n",
                variant,i,gpu?"es":"cpu",m.draw,m.output,m.meshes,meshCalls[i],m.uploads,m.swaps,m.reads,m.cache,m.xform,m.index,m.flush,m.driver);
        }
#endif
        capture("compare",variant);
        return ms;
    }
    case 4:disableCull=value;break;
    case 5:
        if(disableCull)memcpy(reference,image.rgb,sizeof reference);
        else{
            for(int j=0;j<240;j++)for(int i=0;i<320;i++)changed+=image.rgb[j][i]!=reference[j][i];
            frustum+=stats.frustum;hidden+=stats.hidden;grid+=stats.grid;
        }
        break;
    case 6:
        fprintf(stderr,"samples=%d grid=%d frustum=%d hidden=%d pixels_changed=%d\n",value,grid,frustum,hidden,changed);
        if(changed||!frustum||!grid)return fault("visibility regression");
        break;
    case 7:return peakKiB();
    case 8:return millis();
    case 9:
        if(value<0)return fault("tick time");
        tickCosts[clamp(value,0,1000)]++;tickSamples++;above50+=value>50;break;
    case 10:return percentile(clamp(value,1,100));
    case 11:return above50;
    case 12:if(!showFrame())return fault("profile display");return controls();
    case 13:return testing;
    case 14:return layers.bytes;
    case 15:fprintf(stderr,"full ticks=%u p95=%d p99=%d over50=%u peakKiB=%d\n",tickSamples,percentile(95),percentile(99),above50,peakKiB());break;
    case 16:if(value>0&&value<=250)SDL_Delay(value);break;
    default:return fault("sample operation");
    }
    return 0;
}
