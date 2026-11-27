#!/usr/bin/env python3
"""Gera data/tail116_<idioma>.lang: os 17 textos que a 1.1.6 acrescentou ao fim do .lang (indices 675..691). Formato: [tam BE16][utf-8]."""
import os,sys
T={
'pt':["Assistir a um vídeo","Curtir o GoF no Facebook","Curtir a Fishlabs no Facebook","Inscrever-se no canal do YouTube","Seguir-nos no Twitter","Dar 5 estrelas na avaliação","Ganhar créditos","Grátis","indisponível no momento","já ganho","Créditos insuficientes. Ganhe créditos jogando as missões.","Obrigado! Seus créditos foram transferidos para sua conta. O jogo foi salvo.","Ganhe créditos completando missões.","Cancelar","Aguarde.","Compra cancelada","Ocorreu um erro. Tente novamente mais tarde."],
'pt-pt':["Ver um vídeo","Gostar do GoF no Facebook","Gostar da Fishlabs no Facebook","Subscrever o canal do YouTube","Seguir-nos no Twitter","Dar 5 estrelas na avaliação","Ganhar créditos","Grátis","de momento indisponível","já ganho","Créditos insuficientes. Ganhe créditos a cumprir missões.","Obrigado! Os seus créditos foram transferidos para a sua conta. O jogo foi guardado.","Ganhe créditos a cumprir missões.","Cancelar","Aguarde.","Compra cancelada","Ocorreu um erro. Tente novamente mais tarde."],
'pl':["Obejrzyj film","Polub GoF na Facebooku","Polub Fishlabs na Facebooku","Subskrybuj kanał YouTube","Obserwuj nas na Twitterze","Daj 5 gwiazdek w ocenie","Zdobądź kredyty","Za darmo","chwilowo niedostępne","już zdobyte","Za mało kredytów. Zdobywaj je w misjach.","Dziękujemy! Kredyty trafiły na Twoje konto. Gra została zapisana.","Zdobywaj kredyty w misjach.","Anuluj","Czekaj.","Zakup anulowany","Wystąpił błąd. Spróbuj ponownie później."],
'ru':["Смотреть видео","Лайк GoF в Facebook","Лайк Fishlabs в Facebook","Подписка на YouTube","Мы в Twitter","Оценить на 5 звезд","Получить кредиты","Бесплатно","пока недоступно","уже получено","Недостаточно кредитов. Зарабатывайте их в миссиях.","Спасибо! Кредиты зачислены на ваш счет. Игра сохранена.","Зарабатывайте кредиты в миссиях.","Отмена","Подождите.","Покупка отменена","Произошла ошибка. Повторите позже."],
'zh-cn':["观看视频","在Facebook上喜欢GoF","在Facebook上喜欢Fishlabs","关注YouTube频道","在Twitter上关注我们","给游戏打5星","赚取信用点","免费","暂不可用","已获得","信用点不足。完成任务可以赚取信用点。","谢谢！信用点已转入您的账户。游戏已保存。","完成任务可以赚取信用点。","取消","请稍候。","购买已取消","发生错误，请稍后再试。"],
'zh-tw':["觀看影片","在Facebook上喜歡GoF","在Facebook上喜歡Fishlabs","追蹤YouTube頻道","在Twitter上追蹤我們","給遊戲打5星","賺取信用點","免費","暫時無法使用","已獲得","信用點不足。完成任務可以賺取信用點。","謝謝！信用點已轉入您的帳戶。遊戲已儲存。","完成任務可以賺取信用點。","取消","請稍候。","購買已取消","發生錯誤，請稍後再試。"],
'ar':["شاهد فيديو","أعجبني GoF على فيسبوك","أعجبني Fishlabs على فيسبوك","اشترك بقناة يوتيوب","تابعنا على تويتر","قيّم بخمس نجوم","اكسب رصيدًا","مجاني","غير متاح حاليًا","تم الحصول عليه","الرصيد غير كاف. اربح الرصيد من المهام.","شكرًا! تم تحويل رصيدك إلى حسابك. تم حفظ اللعبة.","اربح الرصيد من المهام.","إلغاء","انتظر.","أُلغي الشراء","حدث خطأ. حاول لاحقًا."],
}
out=sys.argv[1] if len(sys.argv)>1 else 'data'
for k,v in T.items():
    assert len(v)==17
    open(os.path.join(out,'tail116_%s.lang'%k),'wb').write(b''.join(len(s.encode()).to_bytes(2,'big')+s.encode() for s in v))
