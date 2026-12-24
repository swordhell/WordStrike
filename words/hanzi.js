/* =====================================================================
   双拼训练（小鹤双拼 / 自然码）用的汉字 / 词语数据
   格式：每个条目 = 汉字 + 拼音（数字声调，1~4，轻声 5，ü 写作 v），用空格分隔。
   例：  中zhong1     绿lv4     中国zhong1guo2     图书馆tu2shu1guan3
   想加自己的字词，直接往字符串里追加即可，双拼编码由游戏按当前方案自动生成。
   ===================================================================== */
window.HANZI_DATA = {

  // ---------- 常用单字（约 300 个） ----------
  chars: `
的de5 一yi1 是shi4 不bu4 了le5 在zai4 人ren2 有you3 我wo3 他ta1 这zhe4 中zhong1 大da4 来lai2 上shang4
国guo2 个ge4 到dao4 说shuo1 们men5 为wei4 子zi3 和he2 你ni3 地di4 出chu1 道dao4 也ye3 时shi2 年nian2
得de2 就jiu4 那na4 要yao4 下xia4 以yi3 生sheng1 会hui4 自zi4 着zhe5 去qu4 之zhi1 过guo4 家jia1 学xue2
对dui4 可ke3 她ta1 里li3 后hou4 小xiao3 么me5 心xin1 多duo1 天tian1 而er2 能neng2 好hao3 都dou1 然ran2
没mei2 日ri4 于yu2 起qi3 还hai2 发fa1 成cheng2 事shi4 只zhi3 作zuo4 当dang1 想xiang3 看kan4 文wen2 无wu2
开kai1 手shou3 十shi2 用yong4 主zhu3 行xing2 方fang1 又you4 如ru2 前qian2 所suo3 本ben3 见jian4 经jing1 头tou2
面mian4 公gong1 同tong2 三san1 已yi3 老lao3 从cong2 动dong4 两liang3 长chang2 知zhi1 民min2 样yang4 现xian4 分fen1
将jiang1 外wai4 但dan4 身shen1 些xie1 与yu3 高gao1 意yi4 进jin4 把ba3 法fa3 此ci3 实shi2 回hui2 二er4
理li3 美mei3 点dian3 月yue4 明ming2 其qi2 种zhong3 声sheng1 全quan2 工gong1 己ji3 话hua4 儿er2 者zhe3 向xiang4
情qing2 问wen4 山shan1 水shui3 火huo3 风feng1 雨yu3 雪xue3 花hua1 草cao3 树shu4 鸟niao3 鱼yu2 马ma3 牛niu2
羊yang2 狗gou3 猫mao1 春chun1 夏xia4 秋qiu1 冬dong1 东dong1 西xi1 南nan2 北bei3 红hong2 黄huang2 蓝lan2 绿lv4
白bai2 黑hei1 女nv3 男nan2 爱ai4 安an1 欧ou1 恩en1 饿e4 熬ao2 昂ang2 鹅e2 偶ou3 啊a1 哦o2
王wang2 张zhang1 李li3 刘liu2 陈chen2 杨yang2 赵zhao4 周zhou1 吴wu2 徐xu2 孙sun1 朱zhu1 胡hu2 郭guo1 林lin2
何he2 电dian4 脑nao3 键jian4 盘pan2 打da3 字zi4 快kuai4 慢man4 光guang1 强qiang2 双shuang1 拼pin1 音yin1 汉han4
语yu3 请qing3 谢xie4 再zai4 早zao3 晚wan3 吃chi1 喝he1 睡shui4 走zou3 跑pao3 飞fei1 车che1 船chuan2 路lu4
桥qiao2 门men2 窗chuang1 床chuang2 书shu1 笔bi3 纸zhi3 画hua4 歌ge1 舞wu3 球qiu2 游you2 泳yong3 军jun1 群qun2
略lve4 决jue2 雄xiong2 穷qiong2 六liu4 九jiu3 七qi1 八ba1 五wu3 四si4 百bai3 千qian1 万wan4 元yuan2 块kuai4
钱qian2 买mai3 卖mai4 贵gui4 便pian2 宜yi2 新xin1 旧jiu4 冷leng3 热re4 暖nuan3 凉liang2 甜tian2 酸suan1 苦ku3
辣la4 咸xian2 香xiang1 臭chou4 轻qing1 重zhong4 远yuan3 近jin4 宽kuan1 窄zhai3 厚hou4 薄bao2 深shen1 浅qian3 圆yuan2
尖jian1 直zhi2 弯wan1 爷ye2 奶nai3 爸ba4 妈ma1 哥ge1 姐jie3 弟di4 妹mei4 叔shu1 姑gu1 舅jiu4 婆po2
孩hai2 朋peng2 友you3 师shi1 医yi1 官guan1 兵bing1 农nong2 商shang1 客ke4 站zhan4 坐zuo4 听ting1 写xie3 读du2
鹤he4 迎ying2 软ruan3 约yue1 娃wa2 怂song3 恿yong3 痴chi1 追zhui1 待dai4 滨bin1 撇pie3 航hang2
`,

  // ---------- 常用词语（两字 / 三字） ----------
  words: `
中国zhong1guo2 学习xue2xi2 电脑dian4nao3 键盘jian4pan2 打字da3zi4 汉语han4yu3 拼音pin1yin1 双拼shuang1pin1
小鹤xiao3he4 自然zi4ran2 输入shu1ru4 方法fang1fa3 练习lian4xi2 时间shi2jian1 朋友peng2you3 老师lao3shi1 学生xue2sheng1
工作gong1zuo4 生活sheng1huo2 世界shi4jie4 你好ni3hao3 谢谢xie4xie5 再见zai4jian4 今天jin1tian1 明天ming2tian1
昨天zuo2tian1 早上zao3shang5 晚上wan3shang5 高兴gao1xing4 美丽mei3li4 强大qiang2da4 光明guang1ming2 春天chun1tian1
冬天dong1tian1 东西dong1xi5 红色hong2se4 黄色huang2se4 蓝色lan2se4 绿色lv4se4 女儿nv3er2 男人nan2ren2
爱情ai4qing2 安全an1quan2 问题wen4ti2 声音sheng1yin1 全部quan2bu4 公司gong1si1 经理jing1li3 电话dian4hua4
手机shou3ji1 知道zhi1dao4 现在xian4zai4 因为yin1wei4 所以suo3yi3 但是dan4shi4 如果ru2guo3 已经yi3jing1
可以ke3yi3 应该ying1gai1 需要xu1yao4 开始kai1shi3 结束jie2shu4 成功cheng2gong1 努力nu3li4 快乐kuai4le4
幸福xing4fu2 健康jian4kang1 运动yun4dong4 音乐yin1yue4 电影dian4ying3 游戏you2xi4 旅游lv3you2 飞机fei1ji1
火车huo3che1 汽车qi4che1 医院yi1yuan4 学校xue2xiao4 商店shang1dian4 银行yin2hang2 公园gong1yuan2 图书馆tu2shu1guan3
自行车zi4xing2che1 计算机ji4suan4ji1 中华zhong1hua2 北京bei3jing1 上海shang4hai3 广州guang3zhou1 深圳shen1zhen4 香港xiang1gang3
月亮yue4liang5 太阳tai4yang2 星星xing1xing5 天空tian1kong1 大海da4hai3 森林sen1lin2 河流he2liu2 雪花xue3hua1
熊猫xiong2mao1 老虎lao3hu3 狮子shi1zi5 兔子tu4zi5 苹果ping2guo3 香蕉xiang1jiao1 西瓜xi1gua1 米饭mi3fan4
面条mian4tiao2 饺子jiao3zi5 牛奶niu2nai3 咖啡ka1fei1 茶叶cha2ye4 认真ren4zhen1 简单jian3dan1 困难kun4nan2
重要zhong4yao4 一起yi1qi3 大家da4jia1 我们wo3men5 他们ta1men5 什么shen2me5 怎么zen3me5 为什么wei4shen2me5
`
};
